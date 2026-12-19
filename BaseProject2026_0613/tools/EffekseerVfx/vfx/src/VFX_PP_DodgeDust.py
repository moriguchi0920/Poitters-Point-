"""VFX_PP_DodgeDust: kick-off of a dive dodge (PoittersPoint). Origin on the ground; +Z is the dodge direction."""
from vfxkit.primitives import *


def recipe():
    return effect('PP_DodgeDust', 'Dodge Kick', 'hit', 'physical', .6, [
        smoke('Kick dust', (150, 130, 106, 255), color_end=(140, 122, 100, 0), count=8, size=(.6, .95), grow=2.0, life=(22, 30),
              delay=0, spawn=dict(shape='Sphere', radius=[0, .25], rotate=False),
              travel=dict(end=[[-.5, .5], [.1, .4], [-1.4, -.7]], easing='EaseOutCubic'), rise=.0002, position=[0, .2, 0]),
        radial_sparks('Speed streaks', 5, (255, 255, 255, 170), color_end=(220, 230, 255, 0), life=(8, 11), length=(.6, 1.1), width=.05,
                      delay=0, **spray([[-.3, .3], [.3, .9], [1.2, 2.2]])),
        tilted_ring('Kick ring', (110, 90, 70, 190), 1.4, life=9, delay=0, thickness=.14, tilt=(-90, 0, 0), position=[0, .06, 0]) | dict(blend='Blend'),
    ], attach='ground', peak=.02, impact=0, delivery=SELF,
       design='Dust kicked backward from the feet, a small flat ring, and a few white streaks along the dive.')
