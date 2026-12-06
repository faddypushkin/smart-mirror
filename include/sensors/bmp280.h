/**
 * @file
 * @brief	API
 */

#ifndef SENSORS_BMP280_H_
#define SENSORS_BMP280_H_

#include <i2c_core.h>

// Sensor Operating Modes
typedef enum {
    BMP280_MODE_SLEEP = 0x00,
    BMP280_MODE_FORCED = 0x01,
    BMP280_MODE_NORMAL = 0x03
} bmp280_operating_mode_t;

// Oversampling Settings
typedef enum {
    BMP280_OSAMPLE_1 = 0x01,
    BMP280_OSAMPLE_2 = 0x02,
    BMP280_OSAMPLE_4 = 0x03,
    BMP280_OSAMPLE_8 = 0x04,
    BMP280_OSAMPLE_16 = 0x05
} bmp280_oversampling_t;

// Standby Time
typedef enum {
    BMP280_STANDBY_0_5_MS = 0x00,
    BMP280_STANDBY_10_MS = 0x01,
    BMP280_STANDBY_20_MS = 0x02,
    BMP280_STANDBY_62_5_MS = 0x03,
    BMP280_STANDBY_125_MS = 0x04,
    BMP280_STANDBY_250_MS = 0x05,
    BMP280_STANDBY_500_MS = 0x06,
    BMP280_STANDBY_1000_MS = 0x07
} bmp280_standby_time_t;

// Filter Settings
typedef enum {
    BMP280_FILTER_OFF = 0x00,
    BMP280_FILTER_2 = 0x01,
    BMP280_FILTER_4 = 0x02,
    BMP280_FILTER_8 = 0x03,
    BMP280_FILTER_16 = 0x04
} bmp280_filter_t;

struct sensors_bmp280 {
	char					*name;
	struct i2c_client		client;

	uint16_t	dig_T1;
	int16_t		dig_T2;
	int16_t		dig_T3;

	uint16_t	dig_P1;
	int16_t		dig_P2;
	int16_t		dig_P3;
	int16_t		dig_P4;
	int16_t		dig_P5;
	int16_t		dig_P6;
	int16_t		dig_P7;
	int16_t		dig_P8;
	int16_t		dig_P9;

	int32_t		t_fine;
};

struct sensors_bmp280_temp {
	int8_t	integer;
	uint8_t	decimal;
};

struct sensors_bmp280_pres {
	int32_t	integer;
	uint8_t	decimal;
};

int sensors_bmp280_get_temp(struct sensors_bmp280 *dev, struct sensors_bmp280_temp *temp);

int sensors_bmp280_get_pres_hp(struct sensors_bmp280 *dev, struct sensors_bmp280_pres *pres);

int sensors_bmp280_get_pres_mmhg(struct sensors_bmp280 *dev);

int sensors_bmp280_init(struct sensors_bmp280 *dev);

#endif /* SENSORS_BMP280_H_ */
