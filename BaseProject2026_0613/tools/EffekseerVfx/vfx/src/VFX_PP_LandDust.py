"""VFX_PP_LandDust: a knocked-down character slams into the ground (PoittersPoint). Origin on the ground."""
from vfxkit.primitives import *


def recipe():
    dust = (150, 128, 104, 255)   # darker than the pale stone floor so it reads on it
    return effect('PP_LandDust', 'Landing Dust', 'hit', 'physical', .7, [
        decal('Impact mark', 'T_SoftCircle', (60, 48, 40, 120), 1.8, life=30, delay=0, blend='Blend', position=[0, .03, 0],
              size_curve=[[0, .4], [12, 1], [100, 1.05]], fade_in=0, fade_out=20),
        tilted_ring('Ground wave', (110, 90, 70, 200), 2.6, life=12, delay=0, thickness=.18, tilt=(-90, 0, 0), position=[0, .08, 0]) | dict(blend='Blend'),
        smoke('Dust roll', dust, color_end=(170, 155, 135, 0), count=10, size=(.8, 1.2), grow=2.0, life=(26, 34), delay=0,
              spawn=dict(shape='Circle', radius=[.3, .5], rotate=True, division=8),
              travel=dict(end=[[1.3, 2.1], 0, 0], easing='EaseOutCubic'), rise=.0002, position=[0, .2, 0]),
        debris('Pebbles', 6, [[-1.0, 1.0], [.4, 1.0], [-1.0, 1.0]], color=(140, 128, 115, 255), size=(.05, .11),
               life=(18, 26), delay=0, floor=.02),
        smoke('Dust puff', (165, 145, 122, 170), count=4, size=(1.0, 1.4), grow=1.5, life=(26, 34), delay=2, rise=.0005, position=[0, .4, 0]),
    ], attach='ground', peak=.02, impact=.3, delivery=dict(kind='area'),
       design='A flat ground wave and a ring of dust that rolls outward and settles, a few pebbles hop, one soft puff rises.')
