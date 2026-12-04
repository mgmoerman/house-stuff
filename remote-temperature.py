#!/usr/bin/env python2

import os
import time

import requests


# 1-Wire sensor configuration and authenticated InfluxDB 2.x write endpoint.
BASE_DIR = '/sys/bus/w1/devices/'
TEMPERATURE_FILE = 'w1_slave'
INFLUX_URL = 'https://www.sonnar.nl:8086/api/v2/write?org=home&bucket=home&precision=s'
INFLUX_TOKEN_FILE = os.path.expanduser('~/.influxdb-token')
POST_TIMEOUT_SECONDS = 10
READ_INTERVAL_SECONDS = 60

SENSORS = [
    ('woonkamer', '28-0316813352ff'),
]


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


def send_reading(sensor_name, temperature):
    payload = 'temperature,sensor={} value={}'.format(sensor_name, temperature)
    with open(INFLUX_TOKEN_FILE, 'r') as handle:
        token = handle.read().strip()

    response = requests.post(
        INFLUX_URL,
        data=payload,
        headers={'Authorization': 'Token {}'.format(token)},
        timeout=POST_TIMEOUT_SECONDS,
    )
    response.raise_for_status()
    return payload


def main():
    os.system('modprobe w1-gpio')
    os.system('modprobe w1-therm')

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
                log('unexpected error: {}'.format(error))

        time.sleep(READ_INTERVAL_SECONDS)


if __name__ == '__main__':
    main()
