import importlib.util
import pathlib
import sys
import tempfile
import types
import unittest
from unittest import mock


if 'requests' not in sys.modules:
    requests_stub = types.ModuleType('requests')
    requests_stub.RequestException = Exception
    requests_stub.get = None
    requests_stub.post = None
    sys.modules['requests'] = requests_stub

SCRIPT = pathlib.Path(__file__).with_name('remote-temperature.py')
SPEC = importlib.util.spec_from_file_location('remote_temperature', SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class FakeResponse(object):
    def __init__(self, data=None):
        self.data = data

    def raise_for_status(self):
        return None

    def json(self):
        return self.data


class RemoteTemperatureTests(unittest.TestCase):
    @mock.patch.object(MODULE.requests, 'get')
    def test_reads_elburg_temperature(self, get):
        get.return_value = FakeResponse({'current': {'temperature_2m': 7.4}})
        self.assertEqual(MODULE.read_elburg_temperature(), 7.4)
        self.assertEqual(get.call_args.kwargs['params']['current'], 'temperature_2m')

    @mock.patch.object(MODULE.requests, 'get')
    def test_rejects_missing_weather_value(self, get):
        get.return_value = FakeResponse({'current': {}})
        with self.assertRaises(RuntimeError):
            MODULE.read_elburg_temperature()

    @mock.patch.object(MODULE.requests, 'post')
    def test_writes_expected_influx_line_protocol(self, post):
        post.return_value = FakeResponse()
        with tempfile.NamedTemporaryFile(mode='w') as token_file:
            token_file.write('secret-token')
            token_file.flush()
            with mock.patch.object(MODULE, 'INFLUX_TOKEN_FILE', token_file.name):
                payload = MODULE.send_reading('elburg_outside', 7.4, 'open_meteo')

        self.assertEqual(
            payload,
            'temperature,sensor=elburg_outside,source=open_meteo value=7.4',
        )
        self.assertEqual(post.call_args.kwargs['data'], payload)


if __name__ == '__main__':
    unittest.main()
