"""VFX_PP_HitLog: a thrown log smashes a character (PoittersPoint). Heavier, wood splinters and a broad dust roll."""
from vfxkit.primitives import *


def recipe():
    hot = (255, 236, 190, 255); orange = (255, 150, 50, 255)
    return effect('PP_HitLog', 'Log Smash', 'hit', 'physical', .72, [
        shadow('Dark backing', (35, 22, 12, 160), 3.8, life=16, delay=4),
        glow('Anticipation', (255, 210, 140, 160), .6, life=5, size_curve=[[0, 1], [100, .3]]),
        flash('Contact flash', WHITE, 4.6, life=5, delay=4, angle=10),
        sprite('Impact burst', 'T_Impact01', hot, color_end=orange, delay=4, life=12, size=3.0,
               size_curve=[[0, .4], [18, 1], [100, 1.15]], rotation=[0, 0, [-20, 20]],
               alpha_texture='T_NoiseTile01', cutoff=DISSOLVE, fade_in=0, fade_out=5, emissive=1.4),
        sprite('Speed lines', 'T_SpeedLines01', hot, delay=4, life=8, size=5.0,
               size_curve=[[0, .4], [40, 1], [100, 1.2]], rotation=[0, 0, [0, 360]], fade_in=0, fade_out=5),
        shell('Air bubble', (255, 225, 180, 190), 1.9, life=12, delay=5),
        tilted_ring('Air wave', (255, 220, 170, 160), 2.4, life=13, delay=5, thickness=.26, tilt=(0, 58, 0)),
        *spark_burst('Sparks', 14, hot, (255, 90, 20, 255), distance=(1.0, 2.4), life=(10, 18), length=(.45, 1.0), delay=4),
        debris('Wood splinters', 10, [[-1.6, 1.6], [.6, 2.2], [-1.6, 1.6]], color=(140, 92, 52, 255), size=(.1, .24),
               life=(28, 38), delay=4, floor=-.9),
        smoke('Dust roll', (180, 160, 135, 200), count=7, size=(.6, .9), grow=1.7, life=(22, 28), delay=6,
              spawn=dict(shape='Circle', radius=[.5, .9], rotate=True, division=7),
              travel=dict(end=[[1.0, 1.7], 0, 0], easing='EaseOutCubic'), rise=.0001, position=[0, -.75, 0]),
    ], peak=.08, impact=1, delivery=MELEE,
       design='A longer gather, a big white star, a jagged orange burst inside an air bubble, a tilted air wave, wood splinters that fly up and land, and a dust roll along the ground.')
