"""The Hollow's numbers, Unreal cm. MUST match Source/DNI/Core/DNILayout3.h (check.py reads the header and compares)."""
import math
import numpy as np
T30 = math.tan(math.radians(30)); C30 = math.cos(math.radians(30)); S30 = .5
SUNDIR = np.array((C30, 0., -S30))
SUNSPOT = np.array((1550., 2150., 0.))
FOOTX = 1550. - 200. / T30                  # 1203.6: ramp meets the floor
RAMPY = (1850., 2450.)
PORTALX = -1200.
TUNH = 550.                                   # clear height square to the floor plane
TUNV = TUNH / C30                             # same, measured vertically (635.1)
SURF = 2200.                                  # outside ground at the daylight end (the town and lift shaft stay at 6400)
HALL = dict(x=(-6600., 3300.), y=(-3400., 2450.), roof=3400., wall_y_west=1700.)
MOUTHX = FOOTX - SURF / T30                   # tunnel floor meets the plaza floor (-9881)
CEILX = FOOTX - (SURF - TUNV) / T30           # tunnel ceiling meets the plaza floor (-8781)
PLAZA = dict(x=(-5200., CEILX), y=(950., 3350.), wall=900.)
MIRROR = SUNSPOT - SUNDIR * (SUNSPOT[0] - (-3080.)) / C30
SHAFT = dict(x=(2800., 3200.), y=(1000., 1400.), top=2200.)
YARD = dict(x=(2450., 3650.), y=(550., 1850.), z=2200., wall=700.)
HOME = (2300., 900., 3300., 2400.)
RECTS = [(-6000., -3100., 1200., 1500.), (1200., -3100., 2300., 2400.), (2300., -3100., 3200., 900.)]
START = np.array((1700., 1950., 0.)); START_YAW, START_PITCH = 180., 22.
def zf(x): return (FOOTX - x) * T30         # ramp / tunnel floor height at x
HUT = np.array((2950., 1950., 0.))
TIMBER = [(x, 2150., zf(x)) for x in (-1400.,)]
