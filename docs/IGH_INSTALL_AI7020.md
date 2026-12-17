# Native IgH on the AI7020-8

## V0.3.0 test version and preserved rollback

Checked on 2026-12-17 on the AI7020-8, Ubuntu 22.04.5 ARM64, L4T R36.4.0,
`5.15.148-tegra`. The [official tags](https://gitlab.com/etherlab.org/ethercat/-/tags)
and a direct remote ref query showed only `1.7-dev` for the 1.7 line.
The [stable-1.7 commit](https://gitlab.com/etherlab.org/ethercat/-/commit/3d929d3f755695ff86db1f764f31b8d562b03292)
pinned in `tools/igh17.rev` identifies itself as 1.7.0. It is a branch
snapshot, without a 1.7 release tag. The [upstream domain implementation](https://gitlab.com/etherlab.org/ethercat/-/blob/3d929d3f755695ff86db1f764f31b8d562b03292/master/domain.c)
contains the segmentation code. No upstream source patch was applied.
All 2708 regular archive files matched the extracted contents after build.

### Capture the existing configuration first

The installed 1.6.14 modules matched the previous build byte for byte.
At the first preflight the modules were unloaded, /dev/EtherCAT0 absent,
and LAN2 was administratively down and unmanaged. No running master needed
to be stopped. We saved `pre-switch.txt`, the V0.2.0 executable (tag
`v0.2.0`, 4801618), Makefile, installation notes, modules and SHA-256
manifest in `build/rollback-1.6.14`. The old `build/igh` prefix is retained
in place and included in that manifest. The installed modules remain in
`/lib/modules/5.15.148-tegra/ethercat`. Keep both prefixes and the backup.
This check verifies the saved reference without changing it.

```bash
sha256sum -c build/rollback-1.6.14/SHA256SUMS
ip -brief link show lan2
nmcli -g GENERAL.STATE device show lan2
ethtool -i lan2
lsmod | grep '^ec_' || true
modinfo -n ec_master
```

On repeat visits, check the running version with
`cat /sys/module/ec_master/version`. `modinfo ec_master` without a file
path still resolves the installed **1.6.14**. If an instance is running,
use its matching CLI. Stop the owning application via SIGINT, allow its
cleanup to finish, confirm idle and inactive with `ethercat master` and
verify PREOP with `ethercat slaves`. Save any changed configuration and
device ACL before unloading. Unload only an idle pair, generic first,
with `sudo rmmod ec_generic` and `sudo rmmod ec_master`. Never force unload.

### Reproduce the separate 1.7 build

Run from the TestToolkit root on this gateway. Reuse the prepared NVIDIA
headers and the local Automake 1.16 extraction from the historical recipe
below. No packages, kernel build, module installation into the system
tree, system service or depmod are needed for the 1.7 test. For a fresh
build directory use the following commands. Do not extract over a live
build. The remote query is informational. The build always uses the pin.

```bash
git ls-remote --refs https://gitlab.com/etherlab.org/ethercat.git \
  'refs/tags/1.7*' 'refs/tags/v1.7*' 'refs/heads/stable-1.7'
(
  set -e
  rev=$(cat tools/igh17.rev)
  cd build
  K=/usr/src/linux-headers-5.15.148-tegra-ubuntu22.04_aarch64/3rdparty/canonical/linux-jammy/kernel-source
  test "$(cat "$K/include/config/kernel.release")" = "$(uname -r)"
  test -s "$K/Module.symvers"
  test ! -e "ethercat-$rev"
  curl -fLsS --proto '=https' "https://gitlab.com/etherlab.org/ethercat/-/archive/$rev/ethercat-$rev.tar.gz" -o "ethercat-$rev.tar.gz"
  echo "acc034ffad54deffa243dff0ba66dec07e0aaca1ebf9728c07b79c3f6db16e45  ethercat-$rev.tar.gz" | sha256sum -c -
  tar -xzf "ethercat-$rev.tar.gz"
  export AUTOMAKE_LIBDIR="$PWD/deps/usr/share/automake-1.16"
  export PERL5LIB="$AUTOMAKE_LIBDIR" ACLOCAL_AUTOMAKE_DIR="$PWD/deps/usr/share/aclocal-1.16"
  export ACLOCAL="$PWD/deps/usr/bin/aclocal-1.16" AUTOMAKE="$PWD/deps/usr/bin/automake-1.16"
  export GIT_CEILING_DIRECTORIES="$PWD" PACKAGE_METADATA_COMMIT="$rev"
  prefix="$PWD/igh-1.7"
  cd "ethercat-$rev"
  ./bootstrap
  ./configure --prefix="$prefix" --with-linux-dir="$K" --enable-generic --disable-eoe --disable-initd --with-systemdsystemunitdir=no
  make -j2 REV="$rev" modules
  make -j2 REV="$rev" all
  make REV="$rev" install
  modinfo master/ec_master.ko
  modinfo devices/ec_generic.ko
) > build/igh-1.7-build.log 2>&1
build/igh-1.7/bin/ethercat version
readelf -p .note.package build/igh-1.7/bin/ethercat
make -B CXXFLAGS='-O2 -g -Werror'
ldd build/fa-testtool | grep libethercat
```

The first archive build picked up the surrounding project's `v0.2.0` via
upstream's fallback `git describe`. Setting the Git ceiling, make variable
`REV` and `PACKAGE_METADATA_COMMIT` as above fixes both version strings
and CLI metadata. For the already built tree we explicitly rebuilt
the two CLI objects with `make -C tool -j2 REV="$rev" -W Command.cpp -W CommandVersion.cpp ethercat`
before the final all/install. The kernel build repeated the existing GCC
11.4 package revision warning. Both modules reported matching vermagic
`5.15.148-tegra SMP preempt mod_unload modversions aarch64`.
The application links `build/igh-1.7/lib/libethercat.so.1.3.0`.
Both snapshots use the same public ecrt version magic. The kernel ioctl
versions are 38 for this 1.7 build and 37 for 1.6.14. Mixing them fails
at device open. For large domains the application also checks the loaded
module revision strings before any CoE changes.

### Load the tested build layout

The AI7020-specific helper refuses an existing master, a wrong kernel or
a mismatched LAN2. It brings up only the approved unmanaged LAN2 and loads
the pinned pair directly via insmod. It grants the local user access only
to the resulting node. No persistent network settings are changed.

```bash
bash tools/start-igh17.sh --check
sudo bash tools/start-igh17.sh
cat /sys/module/ec_{master,generic}/version
build/igh-1.7/bin/ethercat master
build/igh-1.7/bin/ethercat slaves
```

After a reboot this is a manual start. Keep the 1.6.14 module paths and
the project-local 1.7 paths distinct. Start the application only after
confirming the pair, attached MAC and slaves.

On 2026-12-17 the developer ran the helper locally. Both loaded modules
and the CLI reported 1.7.0 at the pinned revision. The [hardware runs](EC100_STREAM_VALIDATION.md)
confirmed OP with 216, 472 and 2264 bytes. At the end of testing the
1.7 pair remained loaded, the master was idle and LAN2 was up.

### Roll back to the installed 1.6.14

First stop the application and verify idle master and PREOP as above.
These commands assume the 1.7 pair is loaded and LAN2 remains up.
Skip the unload commands if no EtherCAT modules are loaded.

```bash
sha256sum -c build/rollback-1.6.14/SHA256SUMS
sudo rmmod ec_generic
sudo rmmod ec_master
sudo modprobe ec_master main_devices=80:34:28:42:00:db
sudo modprobe ec_generic
sudo udevadm settle
sudo setfacl -m u:friedrich:rw /dev/EtherCAT0
cat /sys/module/ec_{master,generic}/version
build/igh/bin/ethercat master
build/igh/bin/ethercat slaves
ldd build/rollback-1.6.14/fa-testtool | grep libethercat
build/rollback-1.6.14/fa-testtool --seconds 5
```

This rollback recipe uses the original, previously tested binary, library
and modules. An in-place live downgrade is not part of the validation.

---

## Historical IgH 1.6.14 installation

The commands below document the original setup with its matching source
tree and Makefile. For V0.3.0 use the separate build above. To return to
the saved V0.2.0 binary, follow the rollback section without reinstalling.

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
