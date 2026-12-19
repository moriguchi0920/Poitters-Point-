"""VFX_PP_Recover: a character gets back up and is briefly invincible (PoittersPoint). Origin at the feet."""
from vfxkit.primitives import *


def recipe():
    gold = (255, 190, 40, 255); soft = (255, 225, 120, 230); deep = (200, 120, 10, 200)
    return effect('PP_Recover', 'Get Up Guard', 'status', 'holy', 1.1, [
        decal('Guard seal shade', 'T_Rune02', deep, 2.3, life=36, delay=0, blend='Blend', position=[0, .035, 0],
              size_curve=[[0, .6], [20, 1], [100, 1.05]], fade_in=6, fade_out=14, spin=.6),
        decal('Guard seal', 'T_Rune02', (255, 200, 80, 230), 2.2, life=40, delay=0, position=[0, .04, 0],
              size_curve=[[0, .6], [20, 1], [100, 1.05]], fade_in=6, fade_out=10, emissive=1.2, spin=.6,
              alpha_texture='T_NoiseTile01', cutoff=dict(start=0, end=.75, easing='EaseInQuadratic')),
        tilted_ring('Rising halo A', gold, 1.0, life=30, delay=2, thickness=.1, tilt=(-90, 0, 0), position=[0, .1, 0])
            | dict(travel=dict(end=[0, 1.8, 0], easing='EaseOutCubic')),
        tilted_ring('Rising halo B', soft, .8, life=30, delay=10, thickness=.08, tilt=(-90, 0, 0), position=[0, .1, 0])
            | dict(travel=dict(end=[0, 1.4, 0], easing='EaseOutCubic')),
        motes('Twinkles', 10, soft, color_end=fade(gold), life=(30, 44), distance=(.3, .8), delay=4, rise=.0012, radius=(.3, .6), position=[0, .4, 0]),
        glow('Body glow', (255, 235, 180, 110), 1.6, life=26, delay=0, fade_in=6, fade_out=14, position=[0, 1.0, 0]),
    ], attach='caster_ground', peak=.1, impact=0, delivery=SELF,
       design='A golden seal turns under the feet while two halos rise around the body and twinkles float up: back on your feet and protected for a moment.')
