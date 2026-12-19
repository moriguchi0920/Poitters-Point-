"""VFX_PP_HitRock: a thrown rock hits a character (PoittersPoint). Short physical hit with stone chips and dust."""
from vfxkit.primitives import *


def recipe():
    hot = (255, 240, 205, 255); amber = (255, 170, 70, 255)
    return effect('PP_HitRock', 'Rock Hit', 'hit', 'physical', .62, [
        shadow('Dark backing', (35, 25, 18, 140), 2.6, life=12, delay=2),
        glow('Anticipation', (255, 220, 160, 150), .4, life=3),
        flash('Contact flash', WHITE, 3.2, life=4, delay=2, angle=24),
        sprite('Impact burst', 'T_Impact01', hot, color_end=amber, delay=2, life=9, size=2.0,
               size_curve=[[0, .45], [20, 1], [100, 1.1]], rotation=[0, 0, [-30, 30]],
               alpha_texture='T_NoiseTile01', cutoff=DISSOLVE, fade_in=0, fade_out=4, emissive=1.3),
        sprite('Speed lines', 'T_SpeedLines01', hot, delay=2, life=6, size=3.2,
               size_curve=[[0, .4], [40, 1], [100, 1.15]], rotation=[0, 0, [0, 360]], fade_in=0, fade_out=4),
        tilted_ring('Air wave', (255, 230, 190, 150), 1.6, life=10, delay=3, thickness=.2, tilt=(0, 58, 0)),
        *spark_burst('Sparks', 12, hot, (255, 120, 30, 255), distance=(.8, 1.9), life=(9, 16), length=(.35, .8), delay=2),
        debris('Stone chips', 7, [[-1.2, 1.2], [.4, 1.6], [-1.2, 1.2]], color=(150, 140, 128, 255), size=(.08, .18),
               life=(24, 34), delay=2, floor=-.9),
        smoke('Dust', (190, 172, 150, 210), color_end=(160, 145, 128, 120), count=4, size=(.6, .9), life=(20, 24), delay=4),
    ], peak=.05, impact=.7, delivery=MELEE,
       design='Two-frame warm glow, white star, a dissolving amber burst with speed lines, a tilted air wave, short sparks, grey stone chips that fall and a little dust.')
