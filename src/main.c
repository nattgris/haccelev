#include "adc.h"
#include "gpio.h"
#include "i2c.h"
#include "rtc.h"
#include "spi.h"
#include "stm32f107xc.h"
#include "stm32f1xx_hal.h"
#include "tim.h"
#include "usart.h"
#include "usb_otg.h"
#include "lvgl.h"
#include <stdint.h>

void SystemClock_Config(void);

static volatile uint16_t adc_cp_in_pos;
static volatile uint16_t adc_cp_in_neg;
static volatile uint16_t adc_temp;
static volatile uint16_t adc_touch_x;
static volatile uint16_t adc_touch_y;
static volatile uint16_t adc_touch_d;

void my_hardware_init(void)
{
	SystemInit();

	HAL_Init();
	SystemClock_Config();

	MX_GPIO_Init();
	MX_ADC1_Init();
	MX_ADC2_Init();
	MX_TIM2_Init();
	MX_RTC_Init();
	MX_SPI3_Init();
	MX_I2C1_Init();
	MX_USART2_UART_Init();
	MX_USB_OTG_FS_PCD_Init();

	if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_ADCEx_Calibration_Start(&hadc2) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_ADCEx_InjectedStart(&hadc2) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_ADCEx_InjectedStart_IT(&hadc1) != HAL_OK) {
		Error_Handler();
	}

	if (HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1) != HAL_OK) {
		Error_Handler();
	}
}

void HAL_ADCEx_InjectedConvCpltCallback(ADC_HandleTypeDef *hadc)
{
	static unsigned touch_state;

	if ((TIM2->CR1 & TIM_CR1_DIR) != 0) {
		adc_cp_in_pos = HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1);
	} else {
		adc_cp_in_neg = HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_1);
	}

	if (touch_state == 0) {
		adc_touch_d = HAL_ADCEx_InjectedGetValue(&hadc2, ADC_INJECTED_RANK_2);
		TOUCH_CTRL_X_GPIO_Port->BSRR = TOUCH_CTRL_X_Pin;
		TOUCH_CTRL_Y_GPIO_Port->BRR = TOUCH_CTRL_Y_Pin;
		touch_state = 1;
	} else if (touch_state == 1) {
		adc_touch_x = HAL_ADCEx_InjectedGetValue(&hadc2, ADC_INJECTED_RANK_1);
		TOUCH_CTRL_X_GPIO_Port->BRR = TOUCH_CTRL_X_Pin;
		TOUCH_CTRL_Y_GPIO_Port->BSRR = TOUCH_CTRL_Y_Pin;
		touch_state = 2;
	} else {
		adc_touch_y = HAL_ADCEx_InjectedGetValue(&hadc2, ADC_INJECTED_RANK_2);
		TOUCH_CTRL_X_GPIO_Port->BRR = TOUCH_CTRL_X_Pin;
		TOUCH_CTRL_Y_GPIO_Port->BRR = TOUCH_CTRL_Y_Pin;
		touch_state = 0;
	}

	adc_temp = HAL_ADCEx_InjectedGetValue(&hadc1, ADC_INJECTED_RANK_2);
}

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

	if (adc_touch_d > 1024) {
		data->point.x = adc_touch_x * TFT_HOR_RES / 4096;
		data->point.y = (4095 - adc_touch_y) * TFT_VER_RES / 4096;
		data->state = LV_INDEV_STATE_PRESSED;
	} else {
		data->state = LV_INDEV_STATE_RELEASED;
	}
}

static void textarea_event_handler(lv_event_t *e)
{
	lv_obj_t *ta = lv_event_get_target_obj(e);
	LV_UNUSED(ta);
	LV_LOG_USER("Enter was pressed. The current text is: %s",
	            lv_textarea_get_text(ta));
}

static void btnm_event_handler(lv_event_t *e)
{
	lv_obj_t *obj = lv_event_get_target_obj(e);
	lv_obj_t *ta = (lv_obj_t*)lv_event_get_user_data(e);
	const char *txt = lv_buttonmatrix_get_button_text(
	        obj, lv_buttonmatrix_get_selected_button(obj));

	if (lv_strcmp(txt, LV_SYMBOL_BACKSPACE) == 0) {
		lv_textarea_delete_char(ta);
	} else if (lv_strcmp(txt, LV_SYMBOL_NEW_LINE) == 0) {
		lv_obj_send_event(ta, LV_EVENT_READY, NULL);
	} else {
		lv_textarea_add_text(ta, txt);
	}
}

void lv_example_textarea_1(void)
{
	lv_obj_t *ta = lv_textarea_create(lv_screen_active());
	lv_obj_set_size(ta, lv_pct(90), lv_pct(20));
	lv_textarea_set_one_line(ta, true);
	lv_textarea_set_password_mode(ta, true);
	lv_obj_align(ta, LV_ALIGN_TOP_MID, 0, 10);
	lv_obj_add_event_cb(ta, textarea_event_handler, LV_EVENT_READY, ta);
	lv_obj_add_state(ta, LV_STATE_FOCUSED); /*To be sure the cursor is visible*/

	static const char *btnm_map[] = {
	    "1", "2", "3", "\n",
	    "4", "5", "6", "\n",
	    "7", "8", "9", "\n",
	    LV_SYMBOL_BACKSPACE, "0", LV_SYMBOL_NEW_LINE, ""
	};

	lv_obj_t *btnm = lv_buttonmatrix_create(lv_screen_active());
	lv_obj_set_size(btnm, lv_pct(90), lv_pct(70));
	lv_obj_align(btnm, LV_ALIGN_BOTTOM_MID, 0, -10);
	lv_obj_add_event_cb(btnm, btnm_event_handler, LV_EVENT_VALUE_CHANGED, ta);
	lv_obj_remove_flag(btnm, LV_OBJ_FLAG_CLICK_FOCUSABLE); /*To keep the text area focused on button clicks*/
	lv_buttonmatrix_set_map(btnm, btnm_map);
}

int main(void)
{
	my_hardware_init();

	/*Initialize LVGL*/
	lv_init();

	/* Initialize LCD bus I/O */
	if (my_lcd_io_init() != 0)
		return 1;

	/*Set millisecond-based tick source for LVGL so that it can track time.*/
	lv_tick_set_cb(HAL_GetTick);

	/*Create a display where screens and widgets can be added*/
	lv_display_t *display = lv_ili9341_create(TFT_HOR_RES, TFT_VER_RES,
	                                          LV_LCD_FLAG_NONE, my_lcd_send_cmd,
	                                          my_lcd_send_color);
	lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565_SWAPPED);

	/*Add rendering buffers to the screen.
	 *Here adding a smaller partial buffer assuming 16-bit (RGB565 color format)*/
	static uint8_t buf[TFT_HOR_RES * TFT_VER_RES / 10 * 2]; /* x2 because of 16-bit color depth */
	lv_display_set_buffers(display, buf, NULL, sizeof(buf),
	                       LV_DISPLAY_RENDER_MODE_PARTIAL);

	/*Create an input device for touch handling*/
	lv_indev_t *indev = lv_indev_create();
	lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
	lv_indev_set_read_cb(indev, my_touch_read_cb);

	/*The drivers are in place; now we can create the UI*/
	lv_example_textarea_1();

	/*Execute the LVGL-related tasks in a loop*/
	while (1) {
		lv_timer_handler();
		HAL_Delay(5); /*Wait a little to let the system breathe*/
	}
}
