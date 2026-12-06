/*
 * @file
 * @brief	interface
 */

#include <errno.h>

#include <sensors/bmp280.h>

#include <mik32_hal.h>

#define BMP280_I2C_ADDR			0x76

// BMP280 Register Addresses
#define BMP280_REG_CALIB		0x88
#define BMP280_REG_CHIPID		0xD0
#define BMP280_REG_RESET		0xE0
#define BMP280_REG_STATUS		0xF3
#define BMP280_REG_CTRL_MEAS	0xF4
#define BMP280_REG_CONFIG		0xF5
#define BMP280_REG_PRESS_MSB	0xF7
#define BMP280_REG_PRESS_LSB	0xF8
#define BMP280_REG_PRESS_XLSB	0xF9
#define BMP280_REG_TEMP_MSB		0xFA
#define BMP280_REG_TEMP_LSB		0xFB
#define BMP280_REG_TEMP_XLSB	0xFC

// BMP280 Chip ID
#define BMP280_CHIPID			0x58

// BMP280 Reset Command
#define BMP280_SOFT_RESET_CMD	0xB6

static int sensors_bmp280_write_register(struct sensors_bmp280 *dev, uint8_t reg, uint8_t value)
{
	uint8_t data[2] = { reg, value };

	return i2c_core_master_write(&dev->client, data, sizeof(data));
}

static int sensors_bmp280_read_registers(struct sensors_bmp280 *dev, uint8_t reg, uint8_t *buf, uint16_t len)
{
	int ret;

	ret = i2c_core_master_write(&dev->client, &reg, sizeof(reg));
	if (ret < 0)
		return ret;

	return i2c_core_master_read(&dev->client, buf, len);
}

// Calibration Data Reading
static int sensors_bmp280_read_calibration_data(struct sensors_bmp280 *dev)
{
    uint8_t calib_data[24] = { 0 };
	int ret;
	// Read calibration data from 0x88 to 0xA1
	// BMP280 uses different registers for calibration
	// For simplicity, assuming calibration data is contiguous (verify from datasheet)
	// In reality, BMP280 has calibration registers spread out
	// Adjust according to datasheet

	// BMP280 has calibration registers from 0x88 to 0xA1
	// Read all calibration data
	ret = sensors_bmp280_read_registers(dev, BMP280_REG_CALIB, calib_data, sizeof(calib_data));
	if (ret < 0)
		return ret;


	// Parse calibration data
	dev->dig_T1 = (uint16_t)(calib_data[1] << 8 | calib_data[0]);
	dev->dig_T2 = (int16_t)(calib_data[3] << 8 | calib_data[2]);
	dev->dig_T3 = (int16_t)(calib_data[5] << 8 | calib_data[4]);

	dev->dig_P1 = (uint16_t)(calib_data[7] << 8 | calib_data[6]);
	dev->dig_P2 = (int16_t)(calib_data[9] << 8 | calib_data[8]);
	dev->dig_P3 = (int16_t)(calib_data[11] << 8 | calib_data[10]);
	dev->dig_P4 = (int16_t)(calib_data[13] << 8 | calib_data[12]);
	dev->dig_P5 = (int16_t)(calib_data[15] << 8 | calib_data[14]);
	dev->dig_P6 = (int16_t)(calib_data[17] << 8 | calib_data[16]);
	dev->dig_P7 = (int16_t)(calib_data[19] << 8 | calib_data[18]);
	dev->dig_P8 = (int16_t)(calib_data[21] << 8 | calib_data[20]);
	dev->dig_P9 = (int16_t)(calib_data[23] << 8 | calib_data[22]);

	return ret;
}

// Set Configuration Function
static int sensors_bmp280_set_configuration(struct sensors_bmp280 *dev, bmp280_operating_mode_t mode,
											bmp280_oversampling_t osrs_t, bmp280_oversampling_t osrs_p,
											bmp280_filter_t filter, bmp280_standby_time_t standby)
{
	uint8_t ctrl_meas = 0;
	uint8_t config = 0;
	int ret;

	// Configure CTRL_MEAS register
	ctrl_meas |= (osrs_t << 5); // Temperature oversampling
	ctrl_meas |= (osrs_p << 2); // Pressure oversampling
	ctrl_meas |= mode;          // Mode

	// Configure CONFIG register
	config |= (filter << 2);    // Filter
	config |= (standby << 5);   // Standby time

	// Write to CTRL_MEAS register
	ret = sensors_bmp280_write_register(dev, BMP280_REG_CTRL_MEAS, ctrl_meas);
	if (ret < 0)
		return ret;
	HAL_ProgramDelayMs(10);

	// Write to CONFIG register
	ret = sensors_bmp280_write_register(dev, BMP280_REG_CONFIG, config);
	if (ret < 0)
		return ret;
	HAL_ProgramDelayMs(20);

	return 0;
}

// Read Raw Data Function
static int sensors_bmp280_read_raw(struct sensors_bmp280 *dev, int32_t *temp_raw, int32_t *pres_raw)
{
	uint8_t data[6];
	int ret;

	// Read temperature and pressure data
	ret = sensors_bmp280_read_registers(dev, BMP280_REG_PRESS_MSB, data, sizeof(data));
	if (ret < 0)
		return ret;

	*pres_raw = ((int32_t)data[0] << 12) | ((int32_t)data[1] << 4) | ((int32_t)(data[2] >> 4));
	*temp_raw = ((int32_t)data[3] << 12) | ((int32_t)data[4] << 4) | ((int32_t)(data[5] >> 4));

	return 0;
}

static void sensors_bmp280_update_t_fine(struct sensors_bmp280 *dev, int32_t adc_t)
{
	int32_t var1, var2;

	var1 = ((((adc_t >> 3) - ((int32_t)dev->dig_T1 << 1))) *
				((int32_t)dev->dig_T2)) >> 11;
	var2 = (((((adc_t >> 4) - ((int32_t)dev->dig_T1)) *
		  ((adc_t >> 4) - ((int32_t)dev->dig_T1))) >> 12) *
		((int32_t)dev->dig_T3)) >> 14;

	dev->t_fine = var1 + var2;
}

int sensors_bmp280_get_temp(struct sensors_bmp280 *dev, struct sensors_bmp280_temp *temp)
{
	int32_t adc_p, adc_t, raw;
	int ret;

	ret = sensors_bmp280_read_raw(dev, &adc_t, &adc_p);
	if (ret)
		return ret;

	sensors_bmp280_update_t_fine(dev, adc_t);
	raw = (dev->t_fine * 5 + 128) >> 8;

	temp->integer = raw / 100;
	temp->decimal = raw % 100;

	return 0;
}

static int32_t sensors_bmp280_compensate_pres(struct sensors_bmp280 *dev, int32_t adc_p)
{
	int64_t var1, var2, p;

	var1 = (int64_t)dev->t_fine - 128000;

	var2 = var1 * var1 * dev->dig_P6
	       + (var1 * dev->dig_P5) * 131072
	       + ((int64_t)dev->dig_P4) * 34359738368LL;

	var1 = ((var1 * var1 * dev->dig_P3) >> 8) +
	       ((var1 * dev->dig_P2) * 4096);
	var1 = (((((int64_t)1 << 47) + var1) *
	         dev->dig_P1) >> 33);

	if (var1 == 0)
		return 0;

	p = ((((1048576 - adc_p) * 2147483648LL) - var2) * 3125) / var1;

	var1 = ((int64_t)dev->dig_P9 *
	        (p >> 13) * (p >> 13)) >> 25;
	var2 = ((int64_t)dev->dig_P8 * p) >> 19;

	p = ((p + var1 + var2) >> 8) +
	    ((int64_t)dev->dig_P7 * 16);

	/* Результат исходного алгоритма имеет формат Q24.8 */
	return (int32_t)(p >> 8);
}

int sensors_bmp280_get_pres_hp(struct sensors_bmp280 *dev, struct sensors_bmp280_pres *pres)
{
	int32_t adc_p, adc_t, raw;
	int ret;

	ret = sensors_bmp280_read_raw(dev, &adc_t, &adc_p);
	if (ret)
		return ret;

	sensors_bmp280_update_t_fine(dev, adc_t);
	raw = sensors_bmp280_compensate_pres(dev, adc_p);

	pres->integer = raw / 100;
	pres->decimal = raw % 100;

	return 0;
}

int sensors_bmp280_get_pres_mmhg(struct sensors_bmp280 *dev)
{
	int32_t adc_p, adc_t, raw;
	int ret;

	ret = sensors_bmp280_read_raw(dev, &adc_t, &adc_p);
	if (ret)
		return ret;

	sensors_bmp280_update_t_fine(dev, adc_t);
	return (sensors_bmp280_compensate_pres(dev, adc_p) * 1000) / 133322;
}

int sensors_bmp280_init(struct sensors_bmp280 *dev)
{
	int ret;

	if (!dev)
		return -EINVAL;

	if (!dev->client.adap)
		return -ENODEV;

	dev->client.addr	= BMP280_I2C_ADDR;

	sensors_bmp280_write_register(dev, BMP280_REG_RESET, BMP280_SOFT_RESET_CMD);
	HAL_ProgramDelayMs(10);

	ret = sensors_bmp280_read_calibration_data(dev);
	if (ret < 0)
		return ret;

	ret = sensors_bmp280_set_configuration(dev, BMP280_MODE_NORMAL, BMP280_OSAMPLE_1, BMP280_OSAMPLE_1, BMP280_FILTER_OFF, BMP280_STANDBY_1000_MS);
    if (ret < 0)
		return ret;

	return 0;
}
