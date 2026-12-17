#!/bin/bash
# AI7020-8 bench only. Load the pinned pair from the project for this boot.
set -euo pipefail
export PATH=/usr/sbin:/usr/bin:/sbin:/bin LC_ALL=C
cd "$(dirname "$0")/.."
rev=$(cat tools/igh17.rev)
[[ $rev =~ ^[0-9a-f]{40}$ ]] || exit 1
tree="build/ethercat-$rev"
master="$tree/master/ec_master.ko"
generic="$tree/devices/ec_generic.ko"
mac=80:34:28:42:00:db

fail() { echo "$*" >&2; exit 1; }
[[ $(uname -r) == 5.15.148-tegra && $(uname -m) == aarch64 ]] || fail "Wrong target kernel"
[[ ! -e /sys/module/ec_master && ! -e /sys/module/ec_generic && ! -e /dev/EtherCAT0 ]] ||
    fail "Existing master or module detected. Check for users before a manual shutdown."
[[ $(cat /sys/class/net/lan2/address) == "$mac" &&
   $(readlink -f /sys/class/net/lan2/device/driver) == /sys/bus/pci/drivers/lan743x &&
   $(nmcli -g GENERAL.STATE device show lan2) == '10 (unmanaged)' ]] || fail "Unexpected LAN2"
for module in "$master" "$generic"; do
    [[ $(modinfo -F version "$module") == "1.7.0 $rev" &&
       $(modinfo -F vermagic "$module") == "$(uname -r) "* ]] || fail "Module mismatch $module"
done
id -u friedrich >/dev/null
if [[ ${1:-} == --check ]]; then
    echo "Target, LAN2 and both 1.7 modules verified. No changes."
    exit 0
fi
[[ $# == 0 && $EUID == 0 ]] || fail "Run sudo bash tools/start-igh17.sh"

# Only undo modules inserted by this invocation if startup fails.
loaded_master=0
loaded_generic=0
cleanup() {
    if (( loaded_generic )); then rmmod ec_generic; fi
    if (( loaded_master )); then rmmod ec_master; fi
}
trap cleanup EXIT
ip link set dev lan2 up
insmod "$master" main_devices="$mac"
loaded_master=1
insmod "$generic"
loaded_generic=1
udevadm settle
[[ -c /dev/EtherCAT0 ]] || fail "No EtherCAT character device"
setfacl -m u:friedrich:rw /dev/EtherCAT0
trap - EXIT
echo "IgH 1.7.0 $rev loaded on lan2"
