#!/bin/sh
#
# Copyright (C) 2026 iris-GmbH infrared & intelligent sensors
#
# SPDX-License-Identifier: MIT

if [ "$#" -lt 2 ]
then
    echo "Usage: $0 [blockdevice] [himx0294 product: ivap|dvmon|imoc|ivqp]"
    exit 1
fi

devpart() {
    dev="$1"
    n="$2"
    lsblk -nrpo NAME,PARTN "$dev" | awk -v n="$n" '$2 == n {print $1}'
}

wait_and_umount() {
    dev="$1"
    name=$(basename "${dev}")
    udevadm settle
    while systemctl list-jobs --no-legend | grep -qE \
        "(run-media-${name}p?[0-9]+\.mount|hip-autorun@${name}p?[0-9]+\.service)"
    do
        sleep 0.5
    done
    lsblk -nrpo NAME,MOUNTPOINT "${dev}" | awk 'NF > 1 {print $2}' | xargs -r umount
}

dev="$1"
product="$2"
artifacts="./artifacts"

a_uboot="${artifacts}/u-boot-dtb-himx0294-${product}.signed"

if [ ! -b "${dev}" ]
then
    echo "${dev} is not a blockdevice"
    exit 1
fi

if [ ! -f "${a_uboot}" ]
then
    echo "Invalid product \"${product}\" - File not found: ${a_uboot}"
    exit 1
fi

a_fitimage="${artifacts}/fitImage.signed"
a_fitimage_provisioning="${artifacts}/fitImage.provisioning.signed"

a_rootfs="${artifacts}/rootfs.squashfs-zst.verity"
a_rootfs_hashdevice="${artifacts}/rootfs.squashfs-zst.hashdevice"
a_rootfs_roothash="${artifacts}/rootfs.squashfs-zst.roothash"
a_rootfs_roothash_signature="${artifacts}/rootfs.squashfs-zst.roothash.signature"

vglabel="hydralvm_provisioning"
vglabel_system="hydralvm"

tmp_mnt="/tmp/mnt"
mkdir -p /tmp/mnt

# put lvm backups to /tmp so lvcreate does not fail due to ro-rootfs
mkdir -p /tmp/lvm
export LVM_SYSTEM_DIR="/tmp/lvm"

copy_verity_artifacts() {
    mnt="$1"
    label="$2"

    cp "${a_rootfs_hashdevice}" "${mnt}/verity/${label}.hashdevice"
    cp "${a_rootfs_roothash}" "${mnt}/verity/${label}.roothash"
    cp "${a_rootfs_roothash_signature}" "${mnt}/verity/${label}.roothash.signature"
}

# remove old fragments of provisioning LVs
lvmdev=$(devpart "${dev}" 4)
if [ ! -z "$lvmdev" ]; then
    lvremove -y --devices "${lvmdev}" "${vglabel_system}"
    vgremove -y --devices "${lvmdev}" "${vglabel_system}"
fi

# remove old fragments of provisioning LVs
vgchange -a n "${vglabel}"
lvremove -y "${vglabel}"
vgremove -y "${vglabel}"

if [ ! -z "$lvmdev" ]; then
    pvremove "${lvmdev}"
fi

# Clean up any LVM remains
rm -rf -- "/dev/${vglabel}"
dmsetup ls --target linear 2>/dev/null | awk "\$1 ~ /^${vglabel}-/ {print \$1}" | xargs -r -n1 dmsetup remove
udevadm settle

# Unmount all partitions on device
wait_and_umount "${dev}"

parted --script "${dev}" \
    mklabel msdos \
    unit MiB \
    mkpart primary 12 140 \
    mkpart primary 140 268 \
    mkpart primary 268 396 \
    mkpart primary 396 100%

# Unmount all partitions on device if they got auto-mounted
wait_and_umount "${dev}"

mkfs.ext4 -qF "$(devpart "${dev}" 1)"
mkfs.ext4 -qF "$(devpart "${dev}" 2)"
mkfs.ext4 -qF "$(devpart "${dev}" 3)"

# prepare LVM
lvmdev=$(devpart "${dev}" 4)
pvcreate -ff -y "${lvmdev}"
vgcreate -ff "${vglabel}" "${lvmdev}"

# prepare bootloader
dd if="${a_uboot}" of="${dev}" bs=1024 seek=1
sync

wait_and_umount "${dev}"

# prepare provisioning fitimage
mount "$(devpart "${dev}" 1)" "${tmp_mnt}"
cp "${a_fitimage_provisioning}" "${tmp_mnt}/fitImage.signed"
cp "${a_fitimage}" "${tmp_mnt}/fitImage.signed.deploy"
umount "${tmp_mnt}"

# Create logical volumes
rootfs_bytes=$(stat -c %s -- "${a_rootfs}")
# no need for alignment as verity images are always a multiple of 512 in size
lvcreate -y -n "rootfs_a" -L "${rootfs_bytes}B" "${vglabel}"
lvcreate -y -n "rootfs_b" -L "${rootfs_bytes}B" "${vglabel}"
lvcreate -y -n "userdata_a" -L 512MB "${vglabel}"
lvcreate -y -n "userdata_b" -L 512MB "${vglabel}"
lvcreate -y -n "keystore" -L 128MB "${vglabel}"
lvcreate -y -n "provisioning" -L 128MB "${vglabel}"
lvcreate -y -n "datastore" -L 128MB "${vglabel}"

lvcreate -y -n "pvsn_rootfs" -L "${rootfs_bytes}B" "${vglabel}"
lvcreate -y -n "pvsn_userdata" -L 512MB "${vglabel}"
lvcreate -y -n "pvsn_provisioning" -L 128MB "${vglabel}"
lvcreate -y -n "pvsn_datastore" -L 128MB "${vglabel}"

vgchange -a y
vgmknodes

# prepare keystore volume (skip rootfs_b artifacts)
keystore_dev="/dev/${vglabel}/keystore"

mkfs.ext4 -qF "${keystore_dev}"
mount "${keystore_dev}" "${tmp_mnt}"
mkdir "${tmp_mnt}/caam" "${tmp_mnt}/verity"
copy_verity_artifacts "${tmp_mnt}" "rootfs_a"
umount "${tmp_mnt}"

# write un-encrypted rootfs_a
dd if="${a_rootfs_gz}" of="/dev/${vglabel}/pvsn_rootfs"
sync

# prepare ext4 volumes
mkfs.ext4 -qF "/dev/${vglabel}/pvsn_userdata"
mkfs.ext4 -qF "/dev/${vglabel}/pvsn_provisioning"
mkfs.ext4 -qF "/dev/${vglabel}/pvsn_datastore"

# Deactivate and rename volume group (see https://bugzilla.redhat.com/show_bug.cgi?id=2086765 on renaming)
vgchange --devices "${lvmdev}" -an "${vglabel}"
vgcfgbackup --devices "${lvmdev}" --file /tmp/hipos-lvm.txt "${vglabel}"
sed -iE "s/\(^\)${vglabel}\(\s*{\)/\1${vglabel_system}\2/" /tmp/hipos-lvm.txt
vgcfgrestore --devices "${lvmdev}" --file /tmp/hipos-lvm.txt -y "${vglabel_system}"

sync
