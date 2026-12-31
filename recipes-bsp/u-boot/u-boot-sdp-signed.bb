# SPDX-License-Identifier: MIT
# Copyright (C) 2026 iris-GmbH infrared & intelligent sensors

SUMMARY = "Signed U-Boot for i.MX6 that boots via uuu"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

inherit deploy

PACKAGE_ARCH = "${MACHINE_ARCH}"

S = "${WORKDIR}/sources"
B = "${WORKDIR}/build"

HAB_CERT_DIR ?= "${HAB_DIR}/crts"

HAB_SRK_TABLE ?= "${HAB_CERT_DIR}/SRK_1_2_3_4_table.bin"
HAB_CSF_CERT ?= "${HAB_CERT_DIR}/CSF1_1_sha256_4096_65537_v3_usr_crt.pem"
HAB_IMG_CERT ?= "${HAB_CERT_DIR}/IMG1_1_sha256_4096_65537_v3_usr_crt.pem"

UBOOT_IMAGE_PREFIX ??= "u-boot-dtb.imx"

DEPENDS = " \
    u-boot \
    u-boot-tools-native \
    cst-native \
"

sign_boot_image() {
    image="$1"
    name=$(basename "$image")

    # Extract authentication blocks from the original image
    info=$(mkimage -l "$image") || bbfatal "Failed to inspect $name"

    hab_blocks=$(echo "$info" | awk '/HAB Blocks:/ {print $3, $4, $5}')
    dcd_blocks=$(echo "$info" | awk '/DCD Blocks:/ {print $3, $4, $5}')

    [ -n "$hab_blocks" ] || bbfatal "Missing HAB blocks in $name"
    [ -n "$dcd_blocks" ] || bbfatal "Missing DCD blocks in $name"

    bbnote "HAB Blocks: $hab_blocks"
    bbnote "DCD Blocks: $dcd_blocks"

    # Clear the DCD pointer in a temporary copy
    cp "$image" "$name.cleardcd"
    chmod u+w "$name.cleardcd"

    dd if=/dev/zero of="$name.cleardcd" bs=1 seek=12 count=4 conv=notrunc

    # Generate the Command Sequence File
    cat > "$name.csf.txt" <<EOF
[Header]
    Version = 4.1
    Hash Algorithm = sha256
    Engine = CAAM
    Engine Configuration = 0
    Certificate Format = X509
    Signature Format = CMS

[Install SRK]
    File = "${HAB_SRK_TABLE}"
    Source index = 0

[Install CSFK]
    File = "${HAB_CSF_CERT}"

[Authenticate CSF]

[Install Key]
    Verification index = 0
    Target index = 2
    File = "${HAB_IMG_CERT}"

[Authenticate Data]
    Verification index = 2
    Blocks = $hab_blocks "$name.cleardcd",\\
             $dcd_blocks "$name.cleardcd"
EOF

    # Sign the image with the cleared DCD pointer
    cst -i "$name.csf.txt" -o "$name.csf.bin" || bbfatal "Failed to sign $name"

    [ -s "$name.csf.bin" ] || bbfatal "Empty CSF for $name"

    # Append the CSF to the original, unmodified image
    cat "$image" "$name.csf.bin" > "$name.sdp.signed"
}

do_compile[file-checksums] += " \
    ${HAB_SRK_TABLE}:True \
    ${HAB_CSF_CERT}:True \
    ${HAB_IMG_CERT}:True \
"

do_compile[cleandirs] = "${B}"

do_compile() {
    for variant in ${UBOOT_SIGNED}; do
        name="${UBOOT_IMAGE_PREFIX}-$variant"
        image="${RECIPE_SYSROOT}/boot/$name"

        [ -f "$image" ] || bbfatal "U-Boot image not found: $image"

        bbnote "Signing $name for SDP"

        sign_boot_image "$image"
    done
}

do_deploy() {
    for variant in ${UBOOT_SIGNED}; do
        install -m 0644 \
            "${B}/${UBOOT_IMAGE_PREFIX}-$variant.sdp.signed" \
            "${DEPLOYDIR}/"
    done
}

addtask deploy after do_compile before do_build
