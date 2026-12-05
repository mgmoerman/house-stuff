import unittest
from datetime import datetime, timedelta, timezone

from aquarea_dynamic import PumpState, decide


CFG = {
    "price": {"block_eur_kwh": 0.40, "release_eur_kwh": 0.35},
    "safety": {"min_room_c": 19.0, "min_outside_c": 5.0, "max_block_minutes": 180, "min_release_minutes": 30},
}


class DecisionTests(unittest.TestCase):
    def setUp(self):
        self.now = datetime(2026, 12, 4, 12, tzinfo=timezone.utc)

    def test_blocks_only_above_upper_threshold(self):
        self.assertTrue(decide(PumpState(), self.now, 0.41, 20, 10, CFG)[0])
        self.assertFalse(decide(PumpState(), self.now, 0.40, 20, 10, CFG)[0])

    def test_hysteresis_keeps_existing_block(self):
        state = PumpState(blocked_since=self.now - timedelta(minutes=20))
        self.assertTrue(decide(state, self.now, 0.36, 20, 10, CFG)[0])
        self.assertFalse(decide(state, self.now, 0.35, 20, 10, CFG)[0])

    def test_safety_always_releases(self):
        state = PumpState(blocked_since=self.now - timedelta(minutes=20))
        self.assertFalse(decide(state, self.now, 1.00, 19, 10, CFG)[0])
        self.assertFalse(decide(state, self.now, 1.00, 21, 5, CFG)[0])
        self.assertFalse(decide(state, self.now, 1.00, None, 10, CFG)[0])

    def test_maximum_block_and_minimum_release(self):
        old = PumpState(blocked_since=self.now - timedelta(minutes=180))
        self.assertFalse(decide(old, self.now, 1.00, 21, 10, CFG)[0])
        recent = PumpState(released_at=self.now - timedelta(minutes=29))
        self.assertFalse(decide(recent, self.now, 1.00, 21, 10, CFG)[0])


if __name__ == "__main__":
    unittest.main()
