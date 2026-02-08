#include "display.h"
#include "lvgl.h"
#include "gpio.h"
#include "analog.h"


#define TFT_HOR_RES 240
#define TFT_VER_RES 320

static inline void output_enable(void)
{
	DISP_DB0_GPIO_Port->CRL = (DISP_DB0_GPIO_Port->CRL
			& ~(GPIO_CRL_CNF0_0 | GPIO_CRL_CNF1_0 | GPIO_CRL_CNF2_0 | GPIO_CRL_CNF3_0 | GPIO_CRL_CNF4_0 | GPIO_CRL_CNF5_0 | GPIO_CRL_CNF6_0 | GPIO_CRL_CNF7_0))
			| (GPIO_CRL_MODE0 | GPIO_CRL_MODE1 | GPIO_CRL_MODE2 | GPIO_CRL_MODE3 | GPIO_CRL_MODE4 | GPIO_CRL_MODE5 | GPIO_CRL_MODE6 | GPIO_CRL_MODE7);
}

static inline void output_disable(void)
{
	DISP_DB0_GPIO_Port->CRL = (DISP_DB0_GPIO_Port->CRL
			& ~(GPIO_CRL_MODE0 | GPIO_CRL_MODE1 | GPIO_CRL_MODE2 | GPIO_CRL_MODE3 | GPIO_CRL_MODE4 | GPIO_CRL_MODE5 | GPIO_CRL_MODE6 | GPIO_CRL_MODE7))
			| (GPIO_CRL_CNF0_0 | GPIO_CRL_CNF1_0 | GPIO_CRL_CNF2_0 | GPIO_CRL_CNF3_0 | GPIO_CRL_CNF4_0 | GPIO_CRL_CNF5_0 | GPIO_CRL_CNF6_0 | GPIO_CRL_CNF7_0);
}

static inline void disp_write_byte(uint8_t data)
{
	DISP_nWR_GPIO_Port->BRR = DISP_nWR_Pin;
	DISP_DB0_GPIO_Port->BSRR = (uint32_t)data | (~(uint32_t)data & 0xff) << 16;
	DISP_nWR_GPIO_Port->BSRR = DISP_nWR_Pin;
}

static uint8_t disp_read_byte(void)
{
	output_disable();
	DISP_nRD_GPIO_Port->BRR = DISP_nRD_Pin;
	for (int i = 0; i < 20; i++) {
		asm volatile ("nop");
	}

	uint8_t data = DISP_DB0_GPIO_Port->IDR;

	DISP_nRD_GPIO_Port->BSRR = DISP_nRD_Pin;
	output_enable();

	return data;
}

static void my_lcd_read_cmd(const uint8_t *cmd, size_t cmd_size, uint8_t *param,
                            size_t param_size)
{
	DISP_DnC_GPIO_Port->BRR = DISP_DnC_Pin;

	for (size_t i = 0; i < cmd_size; i++) {
		disp_write_byte(cmd[i]);
	}

	DISP_DnC_GPIO_Port->BSRR = DISP_DnC_Pin;

	disp_read_byte(); /* Dummy byte */
	for (size_t i = 0; i < param_size; i++) {
		param[i] = disp_read_byte();
	}
}

/* Send command to the LCD controller */
static void my_lcd_send_cmd(lv_display_t *disp, const uint8_t *cmd,
                            size_t cmd_size, const uint8_t *param,
                            size_t param_size)
{
	DISP_DnC_GPIO_Port->BRR = DISP_DnC_Pin;

	for (size_t i = 0; i < cmd_size; i++) {
		disp_write_byte(cmd[i]);
	}

	DISP_DnC_GPIO_Port->BSRR = DISP_DnC_Pin;

	for (size_t i = 0; i < param_size; i++) {
		disp_write_byte(param[i]);
	}
}

/* Send pixel data to the LCD controller */
static void my_lcd_send_color(lv_display_t *disp, const uint8_t *cmd,
                              size_t cmd_size, uint8_t *param,
                              size_t param_size)
{
	my_lcd_send_cmd(disp, cmd, cmd_size, param, param_size);
	lv_display_flush_ready(disp);
}


/* Initialize LCD I/O bus, reset LCD */
static int my_lcd_io_init(void)
{
	DISP_nRD_GPIO_Port->BSRR = DISP_nRD_Pin;
	DISP_nWR_GPIO_Port->BSRR = DISP_nWR_Pin;
	DISP_nRESET_GPIO_Port->BSRR = DISP_nRESET_Pin;
	HAL_Delay(400);
	DISP_nRESET_GPIO_Port->BRR = DISP_nRESET_Pin;
	HAL_Delay(1);
	DISP_nRESET_GPIO_Port->BSRR = DISP_nRESET_Pin;
	HAL_Delay(120);
	DISP_nCS_GPIO_Port->BRR = DISP_nCS_Pin;

	static const uint8_t id_cmd = 0xd3;
	uint8_t id[3];
	my_lcd_read_cmd(&id_cmd, 1, id, sizeof(id));

	if (id[0] != 0 || id[1] != 0x93 || id[2] != 0x41) {
		return -1;
	}

	DISP_BACKLIGHT_GPIO_Port->BSRR = DISP_BACKLIGHT_Pin;
	return 0;
}

static void my_touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
	const struct analog_touch_data *touch = analog_get_touch();

	if (touch->d > 0) {
		data->point.x = touch->x * TFT_HOR_RES / 65536;
		data->point.y = (65535 - touch->y) * TFT_VER_RES / 65536;
		data->state = LV_INDEV_STATE_PRESSED;
	} else {
		data->state = LV_INDEV_STATE_RELEASED;
	}
}

int display_init(void)
{
	/*Initialize LVGL*/
	lv_init();

	/* Initialize LCD bus I/O */
	if (my_lcd_io_init() != 0)
		return -1;

	/*Set millisecond-based tick source for LVGL so that it can track time.*/
	lv_tick_set_cb(HAL_GetTick);

	/*Create a display where screens and widgets can be added*/
	lv_display_t *display = lv_ili9341_create(TFT_HOR_RES, TFT_VER_RES,
	                                          LV_LCD_FLAG_NONE, my_lcd_send_cmd,
	                                          my_lcd_send_color);
	lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565_SWAPPED);

	/*Add rendering buffers to the screen.
	 *Here adding a smaller partial buffer assuming 16-bit (RGB565 color format)*/
	static uint32_t buf[TFT_HOR_RES * TFT_VER_RES / 10 * 2 / 4]; /* x2 because of 16-bit color depth */
	lv_display_set_buffers(display, buf, NULL, sizeof(buf),
	                       LV_DISPLAY_RENDER_MODE_PARTIAL);

	/*Create an input device for touch handling*/
	lv_indev_t *indev = lv_indev_create();
	lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
	lv_indev_set_read_cb(indev, my_touch_read_cb);

	return 0;
}

void display_handler(void)
{
	lv_timer_handler();
}
