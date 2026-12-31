"""Offline tests with synthetic inputs. No game files needed."""
import ctypes as C
import math
import unittest
from drift import ROOT, correction, load, wrap


class GeometryTests(unittest.TestCase):
    def test_no_heading_jump(self):
        front, slip, yaw = correction(200, 0.7, 800, -32700)
        self.assertEqual(front-slip,600)
        self.assertEqual(wrap(yaw+slip),wrap(-32700+200))
        self.assertLessEqual(abs(slip-200),340)


@unittest.skipUnless((ROOT/'dependencias/rolling.so').exists(),'Build rolling.so first')
class DriftTests(unittest.TestCase):
    def setUp(self):
        self.m=load()
        self.reset()

    def reset(self):
        self.m.clear_drift()
        self.angle=C.c_double()

    def step(self, wheel, brake=0., speed=75., gas=1.):
        return self.m.slide(speed,wheel,gas,brake,4,0,0.,0.,self.angle.value,C.byref(self.angle))

    def test_straight_braking_normal_steering_and_low_speed(self):
        for wheel,brake,speed in [(0,1,70),(1,0,75),(1,1,38),(.2,1,75),(1,.15,75)]:
            self.reset()
            self.assertFalse(any(self.step(wheel,brake,speed) for _ in range(90)))

    def test_tap_and_control_in_both_directions(self):
        def angle(wheel):
            self.reset()
            self.step(0,1)
            for _ in range(46):
                mode=self.step(wheel)
            self.assertEqual(mode,1)
            return math.degrees(self.angle.value)
        self.assertGreater(angle(1),angle(.55))
        self.assertAlmostEqual(angle(-1),-angle(1),places=6)

    def test_timeout(self):
        self.step(0,1)
        for _ in range(21):
            self.step(0)
        self.assertFalse(any(self.step(1) for _ in range(40)))

    def test_recovery(self):
        for i in range(55):
            self.step(-1,1 if i<5 else 0)
        self.assertLess(self.angle.value,-.1)
        for _ in range(75):
            mode=self.step(0,gas=0)
        self.assertEqual(mode,0)
