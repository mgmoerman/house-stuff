#!/usr/bin/env python2

import os
import time

import requests


# 1-Wire sensor configuration and authenticated InfluxDB 2.x write endpoint.
BASE_DIR = '/sys/bus/w1/devices/'
TEMPERATURE_FILE = 'w1_slave'
INFLUX_URL = os.environ.get('INFLUX_URL', '')
INFLUX_TOKEN_FILE = os.path.expanduser(os.environ.get(
    'INFLUX_TOKEN_FILE', '~/.influxdb-token'))
POST_TIMEOUT_SECONDS = 10
READ_INTERVAL_SECONDS = 60

SENSOR_ID = os.environ.get('TEMPERATURE_SENSOR_ID', '28-0316813352ff')
SENSORS = [('woonkamer', SENSOR_ID)] if SENSOR_ID else []

# Open-Meteo needs no API key. Current conditions are model data for these
# coordinates, rather than a reading from a sensor installed at the house.
WEATHER_SENSOR_NAME = 'elburg_outside'
WEATHER_SOURCE = 'open_meteo'
WEATHER_URL = 'https://api.open-meteo.com/v1/forecast'
WEATHER_LATITUDE = 52.450
WEATHER_LONGITUDE = 5.850
WEATHER_INTERVAL_SECONDS = 600


def log(message):
    print('{} {}'.format(time.strftime('%Y-%m-%d %H:%M:%S'), message))


def read_temperature(sensor_id):
    sensor_file = os.path.join(BASE_DIR, sensor_id, TEMPERATURE_FILE)

    # A CRC can temporarily be invalid while the 1-Wire sensor is updating.
    for attempt in range(5):
        with open(sensor_file, 'r') as handle:
            lines = handle.readlines()

        if len(lines) >= 2 and lines[0].strip().endswith('YES'):
            equals_pos = lines[1].find('t=')
            if equals_pos != -1:
                return float(lines[1][equals_pos + 2:]) / 1000.0

        time.sleep(0.2)

    raise RuntimeError('sensor {} did not return a valid reading'.format(sensor_id))


def read_elburg_temperature():
    response = requests.get(
        WEATHER_URL,
        params={
            'latitude': WEATHER_LATITUDE,
            'longitude': WEATHER_LONGITUDE,
            'current': 'temperature_2m',
            'temperature_unit': 'celsius',
        },
        timeout=POST_TIMEOUT_SECONDS,
    )
    response.raise_for_status()
    data = response.json()

    try:
        temperature = float(data['current']['temperature_2m'])
    except (KeyError, TypeError, ValueError):
        raise RuntimeError('weather service returned no usable temperature')

    if temperature < -40.0 or temperature > 55.0:
        raise RuntimeError('weather service returned implausible temperature')
    return temperature


def influx_token():
    with open(INFLUX_TOKEN_FILE, 'r') as handle:
        return handle.read().strip()


def send_reading(sensor_name, temperature, source=None):
    tags = 'sensor={}'.format(sensor_name)
    if source:
        tags += ',source={}'.format(source)
    payload = 'temperature,{} value={}'.format(tags, temperature)

    response = requests.post(
        INFLUX_URL,
        data=payload,
        headers={'Authorization': 'Token {}'.format(influx_token())},
        timeout=POST_TIMEOUT_SECONDS,
    )
    response.raise_for_status()
    return payload


def main():
    if not INFLUX_URL:
        raise SystemExit('Set INFLUX_URL in the local collector environment.')
    os.system('modprobe w1-gpio')
    os.system('modprobe w1-therm')
    next_weather_read = 0

    while True:
        for sensor_name, sensor_id in SENSORS:
            try:
                temperature = read_temperature(sensor_id)
                payload = send_reading(sensor_name, temperature)
                log('sent: {}'.format(payload))
            except (IOError, OSError, RuntimeError, ValueError) as error:
                log('sensor error: {}'.format(error))
            except requests.RequestException as error:
                log('InfluxDB unavailable: {}'.format(error))
            except Exception as error:
                # Keep the long-running collector alive on unexpected errors.
                log('unexpected sensor error: {}'.format(error))

        now = time.time()
        if now >= next_weather_read:
            # Schedule before doing network work so a failure cannot cause an
            # API request on every 60-second sensor cycle.
            next_weather_read = now + WEATHER_INTERVAL_SECONDS
            try:
                temperature = read_elburg_temperature()
                payload = send_reading(
                    WEATHER_SENSOR_NAME,
                    temperature,
                    source=WEATHER_SOURCE,
                )
                log('sent: {}'.format(payload))
            except requests.RequestException as error:
                log('weather/InfluxDB unavailable: {}'.format(error))
            except (RuntimeError, ValueError) as error:
                log('weather error: {}'.format(error))
            except Exception as error:
                log('unexpected weather error: {}'.format(error))

        time.sleep(READ_INTERVAL_SECONDS)


if __name__ == '__main__':
    main()
