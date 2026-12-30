/*
 * Copyright (C) 2010-2013 Freescale Semiconductor, Inc.
 * Copyright (C) 2013, Boundary Devices <info@boundarydevices.com>
 * Copyright (C) 2015 DResearch Fahrzeugelektronik GmbH
 *
 * SPDX-License-Identifier:	GPL-2.0+
 */

#include <common.h>
#include <asm/io.h>
#include <asm/arch/clock.h>
#include <asm/arch/imx-regs.h>
#include <asm/arch/iomux.h>
#include <asm/arch/sys_proto.h>
#include <malloc.h>
#include <asm/arch/mx6-pins.h>
#include <errno.h>
#include <asm/gpio.h>
#include <asm/mach-imx/iomux-v3.h>
#include <asm/mach-imx/mxc_i2c.h>
#include <asm/mach-imx/sata.h>
#include <asm/mach-imx/spi.h>
#include <asm/mach-imx/boot_mode.h>
#include <asm/mach-imx/video.h>
#include <asm/mach-imx/hab.h>
#include <fdt_support.h>
#include <linux/libfdt.h>
#include <fsl_esdhc_imx.h>
#include <micrel.h>
#include <miiphy.h>
#include <netdev.h>
#include <asm/arch/crm_regs.h>
#include <asm/arch/mxc_hdmi.h>
#include <i2c.h>
#include <input.h>
#include <netdev.h>
#include <usb/ehci-ci.h>
#include <linux/delay.h>

DECLARE_GLOBAL_DATA_PTR;

#define SPI_PAD_CTRL (PAD_CTL_HYS | PAD_CTL_SPEED_MED |		\
	PAD_CTL_DSE_40ohm     | PAD_CTL_SRE_FAST)

#define WEAK_PULLUP	(PAD_CTL_PUS_100K_UP |			\
	PAD_CTL_SPEED_MED | PAD_CTL_DSE_40ohm | PAD_CTL_HYS |	\
	PAD_CTL_SRE_SLOW)

#define WEAK_PULLDOWN	(PAD_CTL_PUS_100K_DOWN |		\
	PAD_CTL_SPEED_MED | PAD_CTL_DSE_40ohm |			\
	PAD_CTL_HYS | PAD_CTL_SRE_SLOW)

int dram_init(void)
{
	gd->ram_size = imx_ddr_size();

	return 0;
}

#if defined(CONFIG_BOARD_IS_HIMX_DVMON)
static iomux_v3_cfg_t const misc_pads[] = {
	MX6_PAD_GPIO_0__GPIO1_IO00 		| MUX_PAD_CTRL(NO_PAD_CTRL),
	MX6_PAD_GPIO_1__USB_OTG_ID		| MUX_PAD_CTRL(WEAK_PULLUP),
	NEW_PAD_CTRL(MX6_PAD_GPIO_3__XTALOSC_REF_CLK_24M, PAD_CTL_DSE_48ohm|PAD_CTL_SPEED_LOW),
	MX6_PAD_EIM_D31__GPIO3_IO31		| MUX_PAD_CTRL(NO_PAD_CTRL),
};
#else
static iomux_v3_cfg_t const misc_pads[] = {
	MX6_PAD_GPIO_1__USB_OTG_ID		| MUX_PAD_CTRL(WEAK_PULLUP),
	MX6_PAD_KEY_COL4__USB_OTG_OC		| MUX_PAD_CTRL(WEAK_PULLUP),
	MX6_PAD_ENET_RX_ER__GPIO1_IO24		| MUX_PAD_CTRL(WEAK_PULLUP),
#define ENET_RX_ER_GP IMX_GPIO_NR(1, 24)
};
#endif

#if defined(CONFIG_BOARD_IS_HIMX_DVMON)
static iomux_v3_cfg_t const usb_pads[] = {
	MX6_PAD_EIM_D31__GPIO3_IO31 | MUX_PAD_CTRL(NO_PAD_CTRL),
};
#else
static iomux_v3_cfg_t const usb_pads[] = {
	NEW_PAD_CTRL(MX6_PAD_GPIO_3__XTALOSC_REF_CLK_24M, PAD_CTL_DSE_48ohm|PAD_CTL_SPEED_LOW),
	MX6_PAD_GPIO_4__GPIO1_IO04 | MUX_PAD_CTRL(NO_PAD_CTRL),
	MX6_PAD_KEY_ROW4__GPIO4_IO15 | MUX_PAD_CTRL(NO_PAD_CTRL),
};
#endif

#ifdef CONFIG_USB_EHCI_MX6
int board_ehci_hcd_init(int port)
{
	printf("USB init\n");
	imx_iomux_v3_setup_multiple_pads(usb_pads, ARRAY_SIZE(usb_pads));
#if defined(CONFIG_BOARD_IS_HIMX_DVMON)
	gpio_direction_output(IMX_GPIO_NR(3, 31), 1);
#else
	gpio_direction_output(IMX_GPIO_NR(4, 15), 1);
	/* Reset USB hub */
	gpio_direction_output(IMX_GPIO_NR(1, 4), 0);
	mdelay(2);
	gpio_set_value(IMX_GPIO_NR(1, 4), 1);
#endif

	return 0;
}

int board_ehci_power(int port, int on)
{
	return 0;
}

#endif

#ifdef CONFIG_MXC_SPI
int board_spi_cs_gpio(unsigned bus, unsigned cs)
{
	return (bus == 0 && cs == 0) ? (IMX_GPIO_NR(3, 19)) : -1;
}

static iomux_v3_cfg_t const ecspi1_pads[] = {
	/* SS1 */
	MX6_PAD_EIM_D19__GPIO3_IO19  | MUX_PAD_CTRL(NO_PAD_CTRL),
	MX6_PAD_EIM_D17__ECSPI1_MISO | MUX_PAD_CTRL(SPI_PAD_CTRL),
	MX6_PAD_EIM_D18__ECSPI1_MOSI | MUX_PAD_CTRL(SPI_PAD_CTRL),
	MX6_PAD_EIM_D16__ECSPI1_SCLK | MUX_PAD_CTRL(SPI_PAD_CTRL),
};

static void setup_spi(void)
{
	imx_iomux_v3_setup_multiple_pads(ecspi1_pads,
					 ARRAY_SIZE(ecspi1_pads));
}
#endif

#if defined(CONFIG_BOARD_IS_HIMX_IMOC) || \
	defined(CONFIG_BOARD_IS_HIMX_IVAP)

#define SMI_PHY_COMMAND_REGISTER 0x18
#define SMI_PHY_DATA_REGISTER    0x19
#define MARVELL_GLOBAL2_ADDR 0x1C
#define SMI_BUSY_BIT 15
#define PHY_SPEED_1000 0xe00
#define PHY_SPEED_100  0x0
/*
 * Reads a Marvell register from the MII Management serial interface
 */
static unsigned short marvell_phy_read(int phyaddr, int phyreg)
{
	const char* devname = miiphy_get_current_dev();
	unsigned short val;
	int cmd = 0x9800;
	cmd |= ((phyaddr & 0x1F) << 5);
	cmd |= (phyreg & 0x1F);
	miiphy_write(devname, MARVELL_GLOBAL2_ADDR, SMI_PHY_COMMAND_REGISTER, cmd);

	for (;;) {
		miiphy_read(devname, MARVELL_GLOBAL2_ADDR, SMI_PHY_COMMAND_REGISTER, &val);
		if (!(val & (1 << SMI_BUSY_BIT))) {
			break;
		}
	}
	miiphy_read(devname, MARVELL_GLOBAL2_ADDR, SMI_PHY_DATA_REGISTER, &val);
	return val;
}

/*
 * Writes a Marvell register to the MII Management serial interface
 */
static void marvell_phy_write(int phyaddr, int phyreg, int phydata)
{
	const char* devname = miiphy_get_current_dev();
	int cmd = 0x9400;
	cmd |= ((phyaddr & 0x1F) << 5);
	cmd |= (phyreg & 0x1F);

	miiphy_write(devname, MARVELL_GLOBAL2_ADDR, SMI_PHY_DATA_REGISTER, phydata);
	miiphy_write(devname, MARVELL_GLOBAL2_ADDR, SMI_PHY_COMMAND_REGISTER, cmd);
	for (;;) {
		unsigned short val;
		miiphy_read(devname, MARVELL_GLOBAL2_ADDR, SMI_PHY_COMMAND_REGISTER, &val);
		if (!(val & (1 << SMI_BUSY_BIT))) {
			break;
		}
	}
}

static void set_phy_speed(int phyaddr, int phydata)
{
	marvell_phy_write(phyaddr, MII_CTRL1000, phydata);

	// On port 6 is a real external phy. No reset
	if(6 == phyaddr) { return; }

	// reset to take effect
	int ctrl = marvell_phy_read(phyaddr, MII_BMCR);
	marvell_phy_write(phyaddr, MII_BMCR, ctrl|BMCR_RESET);
	while (marvell_phy_read(phyaddr, MII_BMCR) & BMCR_RESET) {
		udelay(250000);
		printf(".");
	}
}

static void phy_speed(void)
{
	int i;
	char *lanspeed = env_get("lanspeed");

#if defined(CONFIG_BOARD_IS_HIMX_IMOC)
	for(i=0; i<2; ++i) {
		if(lanspeed && strlen(lanspeed)>i && lanspeed[i]=='g') {
			set_phy_speed(i, PHY_SPEED_1000);
		} else {
			set_phy_speed(i, PHY_SPEED_100);
		}
	}
#elif defined(CONFIG_BOARD_IS_HIMX_IVAP)
	for(i=0; i<6; ++i) {
		int port;
		switch (i) {
		case 3: port = 4; break;
		case 4: port = 3; break;
		case 5: port = 6; break;
		default: port = i; break;
		}
		if(lanspeed && strlen(lanspeed)>i && lanspeed[i]=='g') {
			set_phy_speed(port, PHY_SPEED_1000);
		} else {
			set_phy_speed(port, PHY_SPEED_100);
		}
	}
#endif
}

int board_phy_config(struct phy_device *phydev)
{
#if defined(CONFIG_BOARD_IS_HIMX_IMOC) || \
	defined(CONFIG_BOARD_IS_HIMX_IVAP)
	unsigned short val;
	const char* devname = miiphy_get_current_dev();

	miiphy_read(devname, 0x10, 0x3, &val);
	if (((val & 0xFFF0) == 0x1760) || ((val & 0xFFF0) == 0x1720) || ((val & 0xfff0) == 0x3520)) {
		printf("Marvell Switch 0x176/0x172/0x352 detected\n");

		phy_speed();

		/* Enable Tx and Rx RGMII delay on CPU port. */
		/* Enable Forced Flow Control on CPU port. */
		miiphy_read(devname, 0x15, 0x1, &val);
		val |= 0xC0C0;
		miiphy_write(devname, 0x15, 0x1, val);

#if defined(CONFIG_BOARD_IS_HIMX_IVAP)
		/* Same for port 6 with real external PHY. */
		unsigned short phycontrol = 0xC0C0;
		unsigned short deviceid = marvell_phy_read(0x6, 0x3);
		if ((deviceid & 0xFFF0) == 0x1640) {
			printf("KSZ9131RNX on port 6 detected\n");
			/* No RX delay HYP-28912 */
			phycontrol = 0x40C0;
		} else {
			printf("KSZ9031RNX on port 6\n");
		}
		miiphy_read(devname, 0x16, 0x1, &val);
		val |= phycontrol;
		miiphy_write(devname, 0x16, 0x1, val);
#endif
	}
#endif

	if (phydev->drv->config)
		phydev->drv->config(phydev);

	return 0;
}
#endif

#if defined(CONFIG_VIDEO_IPUV3)

static iomux_v3_cfg_t const backlight_pads[] = {
	/* Backlight on LVDS connector */
	MX6_PAD_SD1_CMD__GPIO1_IO18 | MUX_PAD_CTRL(NO_PAD_CTRL),
#define LVDS_BACKLIGHT_GP IMX_GPIO_NR(1, 18)
};

static void do_enable_hdmi(struct display_info_t const *dev)
{
	imx_enable_hdmi_phy();
}

static int detect_i2c(struct display_info_t const *dev)
{
	struct udevice *idev, *ibus;
	int ret;

	ret = uclass_get_device_by_seq(UCLASS_I2C, dev->bus, &ibus);
	if (ret)
		return 0;

	return (0 == dm_i2c_probe(ibus, dev->addr, 0, &idev));
}

static void enable_lvds(struct display_info_t const *dev)
{
	struct iomuxc *iomux = (struct iomuxc *)
				IOMUXC_BASE_ADDR;
	u32 reg = readl(&iomux->gpr[2]);
	reg |= IOMUXC_GPR2_DATA_WIDTH_CH0_24BIT;
	writel(reg, &iomux->gpr[2]);
	gpio_direction_output(LVDS_BACKLIGHT_GP, 1);
}

struct display_info_t const displays[] = {{
	.bus	= 0,
	.addr	= 0x50,
	.pixfmt	= IPU_PIX_FMT_RGB24,
	.detect	= detect_i2c,
	.enable	= do_enable_hdmi,
	.mode	= {
		.name           = "HDMI",
		.refresh        = 60,
		.xres           = 1024,
		.yres           = 768,
		.pixclock       = 15385,
		.left_margin    = 220,
		.right_margin   = 40,
		.upper_margin   = 21,
		.lower_margin   = 7,
		.hsync_len      = 60,
		.vsync_len      = 10,
		.sync           = FB_SYNC_EXT,
		.vmode          = FB_VMODE_NONINTERLACED
} }, {
	.bus	= 0,
	.addr	= 0,
	.pixfmt	= IPU_PIX_FMT_RGB24,
	.detect	= NULL,
	.enable	= enable_lvds,
	.mode	= {
		.name           = "LDB-WXGA",
		.refresh        = 60,
		.xres           = 1280,
		.yres           = 768,
		.pixclock       = 12578,
		.left_margin    = 192,
		.right_margin   = 64,
		.upper_margin   = 3,
		.lower_margin   = 20,
		.hsync_len      = 128,
		.vsync_len      = 7,
		.sync           = FB_SYNC_EXT,
		.vmode          = FB_VMODE_NONINTERLACED
} } };
size_t display_count = ARRAY_SIZE(displays);

int board_cfb_skip(void)
{
	return NULL != env_get("novideo");
}

static void setup_display(void)
{
	struct mxc_ccm_reg *mxc_ccm = (struct mxc_ccm_reg *)CCM_BASE_ADDR;
	struct iomuxc *iomux = (struct iomuxc *)IOMUXC_BASE_ADDR;
	int reg;

	enable_ipu_clock();
	imx_setup_hdmi();
	/* Turn on LDB0,IPU,IPU DI0 clocks */
	reg = __raw_readl(&mxc_ccm->CCGR3);
	reg |=  MXC_CCM_CCGR3_LDB_DI0_MASK;
	writel(reg, &mxc_ccm->CCGR3);

	/* set LDB0, LDB1 clk select to 011/011 */
	reg = readl(&mxc_ccm->cs2cdr);
	reg &= ~(MXC_CCM_CS2CDR_LDB_DI0_CLK_SEL_MASK
		 |MXC_CCM_CS2CDR_LDB_DI1_CLK_SEL_MASK);
	reg |= (3<<MXC_CCM_CS2CDR_LDB_DI0_CLK_SEL_OFFSET)
	      |(3<<MXC_CCM_CS2CDR_LDB_DI1_CLK_SEL_OFFSET);
	writel(reg, &mxc_ccm->cs2cdr);

	reg = readl(&mxc_ccm->cscmr2);
	reg |= MXC_CCM_CSCMR2_LDB_DI0_IPU_DIV;
	writel(reg, &mxc_ccm->cscmr2);

	reg = readl(&mxc_ccm->chsccdr);
	reg |= (CHSCCDR_CLK_SEL_LDB_DI0
		<<MXC_CCM_CHSCCDR_IPU1_DI0_CLK_SEL_OFFSET);
	writel(reg, &mxc_ccm->chsccdr);

	reg = IOMUXC_GPR2_BGREF_RRMODE_EXTERNAL_RES
	     |IOMUXC_GPR2_DI1_VS_POLARITY_ACTIVE_HIGH
	     |IOMUXC_GPR2_DI0_VS_POLARITY_ACTIVE_LOW
	     |IOMUXC_GPR2_BIT_MAPPING_CH1_SPWG
	     |IOMUXC_GPR2_DATA_WIDTH_CH1_18BIT
	     |IOMUXC_GPR2_BIT_MAPPING_CH0_SPWG
	     |IOMUXC_GPR2_DATA_WIDTH_CH0_18BIT
	     |IOMUXC_GPR2_LVDS_CH1_MODE_DISABLED
	     |IOMUXC_GPR2_LVDS_CH0_MODE_ENABLED_DI0;
	writel(reg, &iomux->gpr[2]);

	reg = readl(&iomux->gpr[3]);
	reg = (reg & ~(IOMUXC_GPR3_LVDS0_MUX_CTL_MASK
			|IOMUXC_GPR3_HDMI_MUX_CTL_MASK))
	    | (IOMUXC_GPR3_MUX_SRC_IPU1_DI0
	       <<IOMUXC_GPR3_LVDS0_MUX_CTL_OFFSET);
	writel(reg, &iomux->gpr[3]);

	/* backlights off until needed */
	imx_iomux_v3_setup_multiple_pads(backlight_pads,
					 ARRAY_SIZE(backlight_pads));
	gpio_direction_input(LVDS_BACKLIGHT_GP);
}
#endif

int board_early_init_f(void)
{
#if defined(CONFIG_VIDEO_IPUV3)
	setup_display();
#endif
	return 0;
}

/*
 * Do not overwrite the console
 * Use always serial for U-Boot console
 */
int overwrite_console(void)
{
	return 1;
}

int board_init(void)
{
	struct iomuxc *const iomuxc_regs = (struct iomuxc *)IOMUXC_BASE_ADDR;

	clrsetbits_le32(&iomuxc_regs->gpr[1],
			IOMUXC_GPR1_OTG_ID_MASK,
			IOMUXC_GPR1_OTG_ID_GPIO1);

	imx_iomux_v3_setup_multiple_pads(misc_pads, ARRAY_SIZE(misc_pads));


	/* address of boot parameters */
	gd->bd->bi_boot_params = PHYS_SDRAM + 0x100;

#ifdef CONFIG_MXC_SPI
	setup_spi();
#endif

#ifdef CONFIG_SATA
	setup_sata();
#endif

#if defined(CONFIG_BOARD_IS_HIMX_DVMON)
	// Enable USB
	gpio_request(IMX_GPIO_NR(3, 31), "Enable USB");
	gpio_direction_output(IMX_GPIO_NR(3, 31), 1);
	// Enable Touchscreen
	gpio_request(IMX_GPIO_NR(1, 0), "Enable touchscreen");
	gpio_direction_output(IMX_GPIO_NR(1, 0), 0);
#else
	gpio_request(IMX_GPIO_NR(4, 4), "???");
	gpio_direction_output(IMX_GPIO_NR(4, 4), 1);
	gpio_set_value(IMX_GPIO_NR(4, 4), 0);
	udelay(1000);
	gpio_set_value(IMX_GPIO_NR(4, 4), 1);
#endif
	return 0;
}

#if defined(CONFIG_BOARD_IS_HIMX_DVMON)
static int has_i2c_device(int bus, int addr)
{
	struct udevice *idev, *ibus;
	int ret;

	ret = uclass_get_device_by_seq(UCLASS_I2C, bus, &ibus);
	if (ret)
		return 0;

	for (int i = 0; i < 5; ++i) {
		ret = dm_i2c_probe(ibus, addr, 0, &idev);
		if (0 == ret)
			return 1;
		udelay(10000);
	}
	return 0;
}
#endif

enum HAB_STATE {
	HAB_UNKNOWN,
	HAB_OPEN,
	HAB_SECURE,
};

enum SRK_TYPE {
	SRK_UNKNOWN,
	SRK_EMPTY,
	SRK_SNAKEOIL,
	SRK_DEPLOY,
};

static enum HAB_STATE cached_hab_state = HAB_UNKNOWN;
static enum SRK_TYPE cached_srk_type = SRK_UNKNOWN;

static enum HAB_STATE get_hab_state(void)
{
	int secure_boot_enabled = 0;
	enum hab_config config = 0;
	enum hab_state state = 0;
	enum hab_status hab_return = 0;

	secure_boot_enabled = imx_hab_is_enabled();
	hab_return = hab_rvt_report_status(&config, &state);

	/* validate HAB Audit Events - allow warnings */
	if (hab_return != HAB_SUCCESS && hab_return != HAB_WARNING)
		return HAB_UNKNOWN;

	if (!secure_boot_enabled
		&& config == HAB_CFG_OPEN
		&& state == HAB_STATE_NONSECURE) {
		return HAB_OPEN;
	} else if (secure_boot_enabled
		&& config == HAB_CFG_CLOSED
		&& state == HAB_STATE_TRUSTED) {
		return HAB_SECURE;
	}

	return HAB_UNKNOWN;
}

#define SRK_FUSE_BANK   3
#define SRK_FUSE_WORDS  8

static const u32 SNAKEOIL_SRK[SRK_FUSE_WORDS] = {
	0xCEE801AC, 0x5C1BF8E6, 0xBD5F7D51, 0xDB7126B8,
	0x3243E236, 0xBC05E734, 0x1D503105, 0x73D31C9F
};

static const enum SRK_TYPE get_srk_type(void)
{
	int srk_zero = 0, srk_snakeoil = 0, i;
	u32 fuse_val;

	for (i = 0; i < SRK_FUSE_WORDS; i++) {
		if (fuse_read(SRK_FUSE_BANK, i, &fuse_val)) {
			log_warning("get_srk_type: SRK fuse_read bank=%d word=%d failed\n", SRK_FUSE_BANK, i);
			return SRK_UNKNOWN;
		}
		if (fuse_val == 0x00000000) {
			srk_zero++;
		} else if (fuse_val == SNAKEOIL_SRK[i]) {
			srk_snakeoil++;
		}
	}
	if (srk_zero == SRK_FUSE_WORDS) {
		return SRK_EMPTY;
	} else if (srk_snakeoil == SRK_FUSE_WORDS) {
		return SRK_SNAKEOIL;
	}
	/*
	 * All-zeros and all-snakeoil are the only two "known" patterns.
	 * Everything else is a production SRK.
	 */
	return SRK_DEPLOY;
}

void board_generate_fit_conf(void)
{
	char * fdt_file;
	char * fdt_file_basename;
	char fit_conf[32] = "conf-";

	/* Use basename of fdt_file as fit_conf */
	fdt_file = env_get("fdt_file");
	fdt_file_basename = strrchr(fdt_file, '/');
	if (fdt_file_basename) {
		strncpy(fit_conf + strlen(fit_conf), fdt_file_basename + 1,
			sizeof(fit_conf) - strlen(fit_conf) - 1);
		env_set("fit_conf", fit_conf);
	} else {
		env_set("fit_conf", fdt_file);
	}
}

void board_generate_bootcmd(void)
{
	int firmware_env = env_get_ulong("firmware", 10, 0);
	char firmware;
	char altfirmware;
	char bootcmd[64];
	char altbootcmd[128];
	int upgrade_available = env_get_ulong("upgrade_available", 10, 0);
	int ustate = env_get_ulong("ustate", 10, 0);

	if ((upgrade_available == 1) && (ustate == 1)) {
		if (firmware_env == 1) {
			firmware = 'a';
			altfirmware = 'b';
			firmware_env = 0;
		} else {
			firmware = 'b';
			altfirmware = 'a';
			firmware_env = 1;
		}
		env_set_ulong("firmware", firmware_env);
		ustate = 2;
		env_set_ulong("ustate", ustate);
		env_save();
	} else {
		if (firmware_env == 1) {
			firmware = 'b';
			altfirmware = 'a';
		} else {
			firmware = 'a';
			altfirmware = 'b';
		}
	}

	snprintf(bootcmd, sizeof(bootcmd), "run setup_part_%c; run do_fitboot; reset;", firmware);
	if (upgrade_available && cached_hab_state == HAB_OPEN) {
		/* on insecure boards, we allow legacy_boot on update */
		snprintf(altbootcmd, sizeof(altbootcmd),
			"run setup_part_%c; run do_fitboot; setenv bootroot /dev/mmcblk" HIMX_DEFAULT_LINUX_DEV "p2; run do_legacyboot; reset;",
			altfirmware);
	} else {
		snprintf(altbootcmd, sizeof(altbootcmd), "run setup_part_%c; run do_fitboot; reset;", altfirmware);
	}

	env_set("bootcmd", bootcmd);
	env_set("altbootcmd", altbootcmd);
}

int board_late_init(void)
{
#if defined(CONFIG_BOARD_IS_HIMX_IVAP)
	gpio_direction_input(ENET_RX_ER_GP);
	if (0 == gpio_get_value(ENET_RX_ER_GP) &&
	    !strcmp(env_get("fdt_file"), CONFIG_DEFAULT_FDT_FILE)) {
		char *fdt = HIMX_DEFAULT_FDT_FILE_DVREC;
		printf("Detected DVREC\n");
		if (is_cpu_type(MXC_CPU_MX6QP)) {
			fdt = HIMX_DEFAULT_FDT_FILE_DVREC_P;
		}
		if (env_set("fdt_file", fdt)) {
			printf("env_set: fdt_file '%s' failed\n", fdt);
		}
	}
#elif defined(CONFIG_BOARD_IS_HIMX_DVMON)
	/* If a touch controller is detected, then the touch display is
	   connected and the alternative device tree is used. */
	if (has_i2c_device(0, 0x5c)) {
		if(!strcmp(env_get("fdt_file"), CONFIG_DEFAULT_FDT_FILE)) {
			char *fdt = HIMX_DEFAULT_FDT_FILE_DVMON_2;
			printf("dvmon: detected touch use alternative fdt\n");
			if (env_set("fdt_file", fdt)) {
				printf("env_set: fdt_file '%s' failed\n", fdt);
			}
		}
	}
#endif

	cached_hab_state = get_hab_state();
	cached_srk_type = get_srk_type();

	printf("Detected HAB_STATE = ");
	switch (cached_hab_state) {
		case HAB_OPEN: printf("HAB_OPEN\n"); break;
		case HAB_SECURE: printf("HAB_SECURE\n"); break;
		default: printf("unknown\n"); break;
	}
	printf("Detected SRK_TYPE = ");
	switch (cached_srk_type) {
		case SRK_EMPTY: printf("SRK_EMPTY\n"); break;
		case SRK_SNAKEOIL: printf("SRK_SNAKEOIL\n"); break;
		case SRK_DEPLOY: printf("SRK_DEPLOY\n"); break;
		default: printf("unknown\n"); break;
	}

	board_generate_fit_conf();

	board_generate_bootcmd();

	return 0;
}

int ft_board_setup(void *blob, struct bd_info *bd)
{
	int off, ret;
	const char *state, *srk;

	switch (cached_hab_state) {
		case HAB_OPEN: state = "insecure"; break;
		case HAB_SECURE: state = "secure"; break;
		default: state = "unknown"; break;
	}

	switch (cached_srk_type) {
		case SRK_EMPTY: srk = "empty"; break;
		case SRK_SNAKEOIL: srk = "snakeoil"; break;
		case SRK_DEPLOY: srk = "deploy"; break;
		default: srk = "unknown"; break;
	}

	off = fdt_path_offset(blob, "/chosen");
	if (off < 0) {
		if (off != -FDT_ERR_NOTFOUND)
			return off; /* propagate real FDT error */
		off = fdt_add_subnode(blob, 0, "chosen");
	}
	if (off < 0) {
		log_warning("/ft_board_setup: chosen node could not be added to DT\n");
		return 0;
	}

	/* write iris specific properties */
	ret = fdt_setprop_string(blob, off, "iris,hab-state", state);
	if (ret)
		log_warning("ft_board_setup: setprop hab-state failed: %s\n", fdt_strerror(ret));
	ret = fdt_setprop_string(blob, off, "iris,hab-srk", srk);
	if (ret)
		log_warning("ft_board_setup: setprop hab-srk failed: %s\n", fdt_strerror(ret));

	return 0;
}

int checkboard(void)
{
#if defined(CONFIG_BOARD_IS_HIMX_IMOC)
	puts("Board: himx0294-imoc\n");
#elif defined(CONFIG_BOARD_IS_HIMX_IVAP)
	puts("Board: himx0294-ivap/dvrec\n");
#elif defined(CONFIG_BOARD_IS_HIMX_DVMON)
	puts("Board: himx0294-dvmon\n");
#else
	puts("Board: himx0294-???\n");
#endif
	return 0;
}

#ifdef CONFIG_CMD_BMODE
static const struct boot_mode board_boot_modes[] = {
	/* 4 bit bus width */
	{"mmc0",	MAKE_CFGVAL(0x40, 0x30, 0x00, 0x00)},
	{"mmc1",	MAKE_CFGVAL(0x40, 0x38, 0x00, 0x00)},
	{NULL,		0},
};
#endif

int misc_init_r(void)
{
#if defined(CONFIG_BOARD_IS_HIMX_IVAP)
	gpio_request(ENET_RX_ER_GP, "Detect DVREC");
	gpio_request(IMX_GPIO_NR(4, 15), "Enable USB OTG PWR");
	gpio_request(IMX_GPIO_NR(1, 4), "Reset USB");
#endif

#ifdef CONFIG_CMD_BMODE
	add_board_boot_modes(board_boot_modes);
#endif
	return 0;
}
