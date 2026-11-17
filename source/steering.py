"""Progressive steering with a time-based low-pass filter."""
import math
class Steering:
    def __init__(self):self.value=0.0
    @staticmethod
    def curve(raw):
        raw=max(-1.0,min(1.0,raw))
        amount=max(0.0,(abs(raw)-.08)/.92)
        return math.copysign(amount**1.7,raw)
    def update(self,raw,dt):
        target=self.curve(raw)
        alpha=-math.expm1(-max(0.0,min(dt,.1))/.04)
        self.value+=(target-self.value)*alpha
        if abs(self.value)<.0002:self.value=0.0
        return self.value
