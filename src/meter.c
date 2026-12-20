#include "meter.h"
#include "common.h"
#include <spi.h>
#include <gpio.h>
#include <stdbool.h>

enum m90e26_reg {
	SoftReset = 0x00, /**< Software Reset                                 */
	SysStatus = 0x01, /**< System Status                                  */
	FuncEn    = 0x02, /**< Function Enable                                */
	SagTh     = 0x03, /**< Voltage Sag Threshold                          */
	SmallPMod = 0x04, /**< Small-Power Mode                               */
	LastData  = 0x06, /**< Last Read/Write SPI/UART Value                 */
	LSB       = 0x08, /**< RMS/Power 16-bit LSB                           */
	CalStart  = 0x20, /**< Calibration Start Command                      */
	PLconstH  = 0x21, /**< High Word of PL_Constant                       */
	PLconstL  = 0x22, /**< Low Word of PL_Constant                        */
	Lgain     = 0x23, /**< L Line Calibration Gain                        */
	Lphi      = 0x24, /**< L Line Calibration Angle                       */
	Ngain     = 0x25, /**< N Line Calibration Gain                        */
	Nphi      = 0x26, /**< N Line Calibration Angle                       */
	PStartTh  = 0x27, /**< Active Startup Power Threshold                 */
	PNolTh    = 0x28, /**< Active No-Load Power Threshold                 */
	QStartTh  = 0x29, /**< Reactive Startup Power Threshold               */
	QNolTh    = 0x2A, /**< Reactive No-Load Power Threshold               */
	MMode     = 0x2B, /**< Metering Mode Configuration                    */
	CS1       = 0x2C, /**< Checksum 1                                     */
	AdjStart  = 0x30, /**< Measurement Calibration Start Command          */
	Ugain     = 0x31, /**< Voltage rms Gain                               */
	IgainL    = 0x32, /**< L Line Current rms Gain                        */
	IgainN    = 0x33, /**< N Line Current rms Gain                        */
	Uoffset   = 0x34, /**< Voltage Offset                                 */
	IoffsetL  = 0x35, /**< L Line Current Offset                          */
	IoffsetN  = 0x36, /**< N Line Current Offset                          */
	PoffsetL  = 0x37, /**< L Line Active Power Offset                     */
	QoffsetL  = 0x38, /**< L Line Reactive Power Offset                   */
	PoffsetN  = 0x39, /**< N Line Active Power Offset                     */
	QoffsetN  = 0x3A, /**< N Line Reactive Power Offset                   */
	CS2       = 0x3B, /**< Checksum 2                                     */
	APenergy  = 0x40, /**< Forward Active Energy                          */
	ANenergy  = 0x41, /**< Reverse Active Energy                          */
	ATenergy  = 0x42, /**< Absolute Active Energy                         */
	RPenergy  = 0x43, /**< Forward (Inductive) Reactive Energy            */
	RNenergy  = 0x44, /**< Reverse (Capacitive) Reactive Energy           */
	RTenergy  = 0x45, /**< Absolute Reactive Energy                       */
	EnStatus  = 0x46, /**< Metering Status                                */
	Irms      = 0x48, /**< L Line Current rms                             */
	Urms      = 0x49, /**< Voltage rms                                    */
	Pmean     = 0x4A, /**< L Line Mean Active Power                       */
	Qmean     = 0x4B, /**< L Line Mean Reactive Power                     */
	Freq      = 0x4C, /**< Voltage Frequency                              */
	PowerF    = 0x4D, /**< L Line Power Factor                            */
	Pangle    = 0x4E, /**< Phase Angle between Voltage and L Line Current */
	Smean     = 0x4F, /**< L Line Mean Apparent Power                     */
	Irms2     = 0x68, /**< N Line Current rms                             */
	Pmean2    = 0x6A, /**< N Line Mean Active Power                       */
	Qmean2    = 0x6B, /**< N Line Mean Reactive Power                     */
	PowerF2   = 0x6D, /**< N Line Power Factor                            */
	Pangle2   = 0x6E, /**< Phase Angle between Voltage and N Line Current */
	Smean2    = 0x6F, /**< N Line Mean Apparent Power                     */
};

enum m90e26_reg_value {
	SoftReset_Reset   = 0x789A,
	CalAdjStart_Start = 0x5678,
	CalAdjStart_Stop  = 0x8765,
};

static const uint16_t metering_calibration_data[] = {
	0x0024, /* PLconstH */
	0xE5BB, /* PLconstL */
	0x1450, /* Lgain */
	0x0024, /* Lphi */
	0x0000, /* NGain (default) */
	0x0000, /* NPhi (default) */
	0x08BD, /* PStartTh (default) */
	0x0000, /* PNolTh (default) */
	0x0AEC, /* QStartTh (default) */
	0x0000, /* QNolTh (default) */
	0x1422, /* MMode (Lgain=4, others default) */
};

static const uint16_t measurement_calibration_data[] = {
	0x668A, /* Ugain */
	0x57B2, /* IgainL */
	0x0000, /* NGain (default) */
	0x0000, /* Uoffset */
	0x0000, /* IoffsetL */
	0x0000, /* IoffsetN (default) */
	0x0000, /* PoffsetL (default) */
	0x0000, /* QoffsetL (default) */
	0x0000, /* PoffsetN (default) */
	0x0000, /* QoffsetN (default) */
};

static uint16_t calibration_data_checksum(const uint16_t *calibration_data, size_t count)
{
	uint8_t l = 0;
	uint8_t h = 0;

	for (size_t i = 0; i < count; i++) {
		uint16_t data = calibration_data[i];
		l += data + (data >> 8);
		h ^= data ^ (data >> 8);
	}

	return (uint16_t)h << 8 | l;
}

static void cs_low(void)
{
	HAL_GPIO_WritePin(M90E26_nCS_GPIO_Port, M90E26_nCS_Pin, GPIO_PIN_RESET);
}

static void cs_high(void)
{
	HAL_GPIO_WritePin(M90E26_nCS_GPIO_Port, M90E26_nCS_Pin, GPIO_PIN_SET);
}

/* SPI timeout in ms. A transfer takes well under 1 ms. */
#define SPI_TIMEOUT 5

/* Set when any SPI transfer fails. Cleared by meter_clear_error(). */
static bool spi_error;

static uint16_t read_reg(uint8_t reg)
{
	reg |= 0x80;
	uint8_t data[2] = {0, 0};

	cs_low();
	if (HAL_SPI_Transmit(&hspi3, &reg, 1, SPI_TIMEOUT) != HAL_OK ||
	    HAL_SPI_Receive(&hspi3, data, sizeof(data), SPI_TIMEOUT) != HAL_OK) {
		spi_error = true;
	}
	cs_high();

	return (uint16_t)data[0] << 8 | data[1];
}

static void write_reg(uint8_t reg, uint16_t value)
{
	const uint8_t data[3] = {reg, value >> 8, value};
	cs_low();
	if (HAL_SPI_Transmit(&hspi3, data, sizeof(data), SPI_TIMEOUT) != HAL_OK) {
		spi_error = true;
	}
	cs_high();
}

static int calibrate(enum m90e26_reg calreg, enum m90e26_reg csreg, enum m90e26_reg offset,
              const uint16_t *calibration_data, size_t count)
{
	uint16_t checksum;
	write_reg(calreg, CalAdjStart_Start);
	for (size_t i = 0; i < count; i++) {
		write_reg(offset + i, calibration_data[i]);
	}
	checksum = calibration_data_checksum(calibration_data, count);
	if (read_reg(csreg) != checksum) {
		return -1;
	}
	write_reg(csreg, checksum);
	write_reg(calreg, CalAdjStart_Stop);
	return spi_error ? -1 : 0;
}

int meter_init(void)
{
	int ret;
	cs_high();
	spi_error = false;
	write_reg(SoftReset, SoftReset_Reset);
	HAL_Delay(10);
	write_reg(FuncEn, 0);

	ret = calibrate(CalStart, CS1, PLconstH,
	                metering_calibration_data,
	                countof(metering_calibration_data));
	if (ret < 0) {
		return ret;
	}

	ret = calibrate(AdjStart, CS2, Ugain,
	                measurement_calibration_data,
	                countof(measurement_calibration_data));
	if (ret < 0) {
		return ret;
	}
	return 0;
}

uint16_t meter_get_urms(void)
{
	return read_reg(Urms);
}

uint16_t meter_get_irms(void)
{
	return read_reg(Irms);
}

int16_t meter_get_power(void)
{
	return read_reg(Pmean);
}

uint16_t meter_get_status(void)
{
	return read_reg(SysStatus);
}

bool meter_get_error(void)
{
	return spi_error;
}

void meter_clear_error(void)
{
	spi_error = false;
}

uint64_t meter_get_energy_consumed(void)
{
	static uint64_t total_forward_energy;

	/* The energy register clears on read. To guard against corrupted reads,
	 * read the last data register until two consecutive reads are equal.
	 * Give up after a few attempts; the energy is then lost, which only
	 * affects the statistics. */
	uint16_t energy = read_reg(APenergy);
	for (int i = 0; i < 5; i++) {
		uint16_t check_energy = read_reg(LastData);
		if (energy == check_energy) {
			total_forward_energy += energy;
			break;
		}
		energy = check_energy;
	}

	return total_forward_energy;
}
