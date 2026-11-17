import unittest
from steering import Steering
class SteeringTests(unittest.TestCase):
    def test_center_and_full_authority(self):
        for x in [-.08,-.02,0,.02,.08]:self.assertEqual(Steering.curve(x),0)
        self.assertEqual(Steering.curve(1),1);self.assertEqual(Steering.curve(-1),-1)
        self.assertLess(Steering.curve(.5),.3)
    def test_symmetry_and_monotonicity(self):
        values=[Steering.curve(n/100) for n in range(101)]
        self.assertEqual(values,sorted(values))
        for n in range(101):self.assertAlmostEqual(Steering.curve(-n/100),-values[n])
    def test_filter_independent_of_poll_rate(self):
        outputs=[]
        for hz in [100,125,250]:
            s=Steering()
            for _ in range(hz):s.update(.6,1/hz)
            outputs.append(s.value)
        self.assertLess(max(outputs)-min(outputs),1e-10)
    def test_smooth_reversal(self):
        s=Steering()
        for _ in range(100):s.update(1,.008)
        first=s.update(-1,.008)
        self.assertGreater(first,.5)
        for _ in range(30):s.update(-1,.008)
        self.assertLess(s.value,-.99)
if __name__=='__main__':unittest.main()
