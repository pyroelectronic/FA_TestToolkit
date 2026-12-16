# IgH 1.6.14 on the AI7020-8

Native V0.1.0 lab setup on `ai7020-8`, 2026-12-16. Run the blocks in order
from the FA_TESTTOOLKIT root, using Bash. See the [test record](../README.md)
for the scope actually verified. The examples below use this gateway's MAC.

## Identify the target

- Friedrich Automation AI7020, Jetson Orin Nano 4GB, aarch64, Ubuntu 22.04.5
  LTS, NVIDIA L4T R36.4.0, custom `5.15.148-tegra` SMP PREEMPT build #1.
- `lan2` is PCI `0007:01:00.0`, Microchip `1055:7430`, built-in `lan743x`,
  MAC `80:34:28:42:00:db`. NetworkManager reported unmanaged and the initial
  administrative state was DOWN. Leave LAN1 (Realtek `r8168`) alone.
- `/lib/modules/5.15.148-tegra/build` points to an absent BSP build directory
  under `/home/johannes/`. Pass the prepared NVIDIA headers explicitly.
  The installed `nvidia-l4t-kernel-headers` package is
  `5.15.148-tegra-36.4.0-20240912212859`. Its stock configuration differs
  from the custom kernel (including LAN743x). The generic backend uses the
  running Linux network driver. Module loading is the decisive ABI check.

```bash
hostname
uname -a
cat /etc/os-release /etc/nv_tegra_release
ip -br link
lspci -nnk | grep -iA4 'Ethernet controller'
ethtool -i lan2
nmcli device status
K=/usr/src/linux-headers-5.15.148-tegra-ubuntu22.04_aarch64/3rdparty/canonical/linux-jammy/kernel-source
test "$(cat "$K/include/config/kernel.release")" = "$(uname -r)"
ls -l "$K"/{Makefile,Module.symvers,include/generated/autoconf.h,scripts/mod/modpost}
zgrep -E '^CONFIG_(MODULES|MODVERSIONS|PACKET|LAN743X)=' /proc/config.gz
```

## Build the modules, CLI and C library

Source from [EtherLab's stable 1.6 series](https://etherlab.org/en_GB/ethercat),
[tag 1.6.14](https://gitlab.com/etherlab.org/ethercat/-/tags/1.6.14),
[commit 52bd04b0d51ca56cead61a931f02580bf040dfd9](https://gitlab.com/etherlab.org/ethercat/-/commit/52bd04b0d51ca56cead61a931f02580bf040dfd9).
The archive build prints `1.6.14 unknown` because it has no Git metadata.

Already available here were GCC/G++ 11.4.0, make 4.3, autoconf 2.71,
libtool 2.4.6, pkg-config 0.29.2, libelf-dev, flex, bison, curl, tar,
dpkg, kmod, iproute2, udev and acl. Only automake was missing. Extract
the Jammy package locally. The `misc` link resolves its relative links
to `config.sub` and `config.guess` during bootstrap. No package upgrade,
kernel build, BSP change or CMake installation is needed.

```bash
mkdir -p build
(
  set -e
  cd build
  test "$(cat "$K/include/config/kernel.release")" = "$(uname -r)"
  curl -fLsS https://gitlab.com/etherlab.org/ethercat/-/archive/1.6.14/ethercat-1.6.14.tar.gz -o ethercat-1.6.14.tar.gz
  echo '3ca53ee7334b2e985ad3b363545b5e396512cdf7694c94ad4a34363d9d58a24a  ethercat-1.6.14.tar.gz' | sha256sum -c -
  apt-get download automake=1:1.16.5-1.3
  dpkg-deb -x automake_*1.16.5-1.3_all.deb deps
  test -e deps/usr/share/misc || ln -s /usr/share/misc deps/usr/share/misc
  export AUTOMAKE_LIBDIR="$PWD/deps/usr/share/automake-1.16"
  export PERL5LIB="$AUTOMAKE_LIBDIR" ACLOCAL_AUTOMAKE_DIR="$PWD/deps/usr/share/aclocal-1.16"
  export ACLOCAL="$PWD/deps/usr/bin/aclocal-1.16" AUTOMAKE="$PWD/deps/usr/bin/automake-1.16"
  prefix="$PWD/igh"
  tar -xzf ethercat-1.6.14.tar.gz
  cd ethercat-1.6.14
  ./bootstrap
  ./configure --prefix="$prefix" --with-linux-dir="$K" --enable-generic --disable-eoe --disable-initd --with-systemdsystemunitdir=no
  make -j2 modules
  make -j2 all
  make install
  modinfo master/ec_master.ko
  modinfo devices/ec_generic.ko
) > build/igh-build.log 2>&1 && build/igh/bin/ethercat version
tail -20 build/igh-build.log
```

The build issued a compiler version warning. Kbuild compares Ubuntu
11.4.0-1ubuntu1~22.04 with 11.4.0-1ubuntu1~22.04.3. The running kernel
reports Buildroot GCC 11.3.0. Both modules and the installed r8168 show
`5.15.148-tegra SMP preempt mod_unload modversions aarch64`.
The user-space prefix is `build/igh` and the captured log is `build/igh-build.log`.
Keep the prefix when cleaning application builds.

The kernel accepted the modules. It logged `module verification failed:
signature and/or required key missing` for the unsigned external master
and marked the kernel tainted. Signature enforcement was already off.
No signing or kernel settings were changed.

## Install and start

Install only the two required modules. Run once from the project root
after building. Do not overwrite modules in use. On another gateway
recheck the kernel, PCI device, interface, MAC and user first.

```bash
(
  set -e
  cd build/ethercat-1.6.14
  test "$(uname -r)" = 5.15.148-tegra
  sudo install -D -m 0644 master/ec_master.ko /lib/modules/5.15.148-tegra/ethercat/ec_master.ko
  sudo install -D -m 0644 devices/ec_generic.ko /lib/modules/5.15.148-tegra/ethercat/ec_generic.ko
  sudo depmod -a
)
```

Start manually after installation or reboot. The MAC parameter binds master
0 to LAN2. Bring up the existing port before loading the generic module.
The ACL is limited to this device node and expires when the node is removed.
No system service or global device rule is installed. No manual IP address,
route or NetworkManager change is needed. The observed link was 100 Mbit/s
full duplex and unmanaged. Linux also created a link-local IPv6 address.
The local developer ran the privileged steps. The build, CLI and application
ran as `friedrich`. On this gateway the Codex sandbox hides `/dev/EtherCAT0`,
so make the device checks in a native host terminal.

```bash
(
  set -e
  test "$(cat /sys/class/net/lan2/address)" = 80:34:28:42:00:db
  sudo ip link set dev lan2 up
  sudo modprobe ec_master main_devices=80:34:28:42:00:db
  sudo modprobe ec_generic
  sudo udevadm settle
  sudo setfacl -m u:friedrich:rw /dev/EtherCAT0
)
```

## Validate

```bash
ethtool lan2
build/igh/bin/ethercat master
build/igh/bin/ethercat slaves -v
build/igh/bin/ethercat pdos -p 0
make
build/fa-testtool --cycle-us 5000 --seconds 60
```

During the run check `build/igh/bin/ethercat domains -v` and
`build/igh/bin/ethercat slaves` in a second terminal. Expect one EC100 in OP,
a 216-byte domain and a complete WKC of 3. After the application releases
the master, PREOP is normal. If module loading fails, inspect the kernel
log for unknown symbols, version or signature errors and obtain matching
prepared BSP headers and Module.symvers before retrying. Never force-load.
