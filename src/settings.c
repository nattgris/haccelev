#include "settings.h"
#include "i2c.h"

/* The record lives in the 24Cxx EEPROM (I2C address 0x50, 8-bit memory
 * addresses) at 0x40, clear of the serial number and settings of the
 * original firmware at 0x00-0x13. It is 8 bytes and aligned, so it fits in
 * one page even on a 24C02, and is written in a single page write:
 *
 *   0  magic 0xA5
 *   1  version
 *   2  flags (bit 0: charge enable)
 *   3  reserved, 0
 *   4  fallback current in 0.1 A, little-endian
 *   6  CRC-16/MODBUS of bytes 0-5, little-endian
 */
#define EEPROM_I2C_ADDR (0x50 << 1)
#define RECORD_ADDR 0x40
#define RECORD_SIZE 8
#define RECORD_MAGIC 0xA5
#define RECORD_VERSION 1
#define I2C_TIMEOUT_MS 10

/* Write this long after the last change, to avoid wearing the EEPROM while
 * a value is being adjusted. */
#define SAVE_DELAY_MS 2000

static struct settings stored;
static bool stored_valid;
static struct settings pending;
static bool save_pending;
static uint32_t save_time;

static uint16_t crc16_modbus(const uint8_t *buf, unsigned len)
{
	uint16_t crc = 0xffff;
	while (len--) {
		crc ^= *buf++;
		for (int i = 0; i < 8; i++) {
			crc = crc & 1 ? (crc >> 1) ^ 0xa001 : crc >> 1;
		}
	}
	return crc;
}

static void encode(uint8_t *rec, const struct settings *s)
{
	rec[0] = RECORD_MAGIC;
	rec[1] = RECORD_VERSION;
	rec[2] = s->charge_enable ? 1 : 0;
	rec[3] = 0;
	rec[4] = s->fallback_current & 0xff;
	rec[5] = s->fallback_current >> 8;
	uint16_t crc = crc16_modbus(rec, 6);
	rec[6] = crc & 0xff;
	rec[7] = crc >> 8;
}

static bool equal(const struct settings *a, const struct settings *b)
{
	return a->charge_enable == b->charge_enable &&
	       a->fallback_current == b->fallback_current;
}

bool settings_load(struct settings *s)
{
	uint8_t rec[RECORD_SIZE];

	if (HAL_I2C_Mem_Read(&hi2c1, EEPROM_I2C_ADDR, RECORD_ADDR,
	                     I2C_MEMADD_SIZE_8BIT, rec, sizeof(rec),
	                     I2C_TIMEOUT_MS) != HAL_OK) {
		return false;
	}
	if (rec[0] != RECORD_MAGIC || rec[1] != RECORD_VERSION ||
	    crc16_modbus(rec, sizeof(rec)) != 0) {
		return false;
	}

	s->charge_enable = rec[2] & 1;
	s->fallback_current = rec[4] | rec[5] << 8;
	stored = *s;
	stored_valid = true;
	return true;
}

void settings_save(const struct settings *s)
{
	if (stored_valid && equal(s, &stored)) {
		save_pending = false;
		return;
	}
	pending = *s;
	save_pending = true;
	save_time = HAL_GetTick();
}

void settings_poll(void)
{
	if (!save_pending || HAL_GetTick() - save_time < SAVE_DELAY_MS) {
		return;
	}
	save_pending = false;

	uint8_t rec[RECORD_SIZE];
	encode(rec, &pending);
	if (HAL_I2C_Mem_Write(&hi2c1, EEPROM_I2C_ADDR, RECORD_ADDR,
	                      I2C_MEMADD_SIZE_8BIT, rec, sizeof(rec),
	                      I2C_TIMEOUT_MS) == HAL_OK) {
		stored = pending;
		stored_valid = true;
	}
	/* On failure, the next change tries again. The values in use are
	 * unaffected either way. */
}
