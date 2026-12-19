"""VFX_PP_Eliminated: a character is knocked out of the match (PoittersPoint). Origin on the ground at the body."""
from vfxkit.primitives import *


def recipe():
    white = (255, 250, 240, 255); pale = (200, 220, 255, 220); violet = (150, 120, 230, 255)
    return effect('PP_Eliminated', 'Knocked Out', 'element', 'dark', 1.6, [
        flash('KO flash', white, 4.0, life=4, delay=0, position=[0, .6, 0]),
        tilted_ring('KO ring', (255, 240, 220, 200), 3.0, life=16, delay=0, thickness=.22, tilt=(-90, 0, 0), position=[0, .1, 0]),
        smoke('Poof', (120, 112, 135, 230), color_end=(100, 95, 115, 0), count=7, size=(.7, 1.1), grow=1.6, life=(30, 40), delay=1,
              spawn=dict(shape='Sphere', radius=[.2, .6], rotate=False), rise=.0005, position=[0, .5, 0]),
        sprite('Soul shade', 'T_SoftCircle', (60, 80, 150, 150), delay=8, life=60, size=1.1, blend='Blend', size_curve=[[0, .3], [15, 1], [100, .6]],
               fade_in=8, fade_out=24, position=[0, .9, 0])
            | dict(travel=dict(end=[0, 3.2, 0], easing='EaseOutQuadratic')),
        sprite('Soul', 'T_Glow01', pale, delay=8, life=60, size=.9, size_curve=[[0, .3], [15, 1], [100, .6]],
               fade_in=8, fade_out=24, emissive=1.4, position=[0, .9, 0])
            | dict(travel=dict(end=[0, 3.2, 0], easing='EaseOutQuadratic')),
        motes('Soul trail', 14, pale, color_end=fade(violet), life=(30, 46), distance=(.1, .35), delay=10, rise=.0018,
              radius=(.05, .25), position=[0, 1.0, 0]),
        *spark_burst('Stars', 8, (255, 235, 150, 255), (255, 180, 60, 255), distance=(.8, 1.6), life=(14, 22), length=(.2, .4),
                     delay=0, gravity=.001),
    ], attach='ground', peak=.02, impact=.6, light=(.8, .8, 1), delivery=dict(kind='area'),
       design='A white KO flash and flat ring, a grey poof, then a pale soul light drifts slowly up with a trail of fading motes.')
