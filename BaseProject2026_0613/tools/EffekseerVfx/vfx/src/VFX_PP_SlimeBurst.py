"""VFX_PP_SlimeBurst: a red slime explodes (PoittersPoint). Fiery blast with goo droplets; origin on the ground."""
from vfxkit.primitives import *


def recipe():
    white = (255, 245, 225, 255); pink = (255, 120, 140, 255); red = (220, 40, 50, 255); orange = (255, 130, 40, 255)
    Y = 1.0   # blast centre above the ground origin
    return effect('PP_SlimeBurst', 'Slime Burst', 'element', 'fire', 1.2, [
        decal('Scorch', 'T_Crack01', (40, 22, 24, 170), 3.6, life=50, delay=6, blend='Blend', position=[0, .03, 0],
              size_curve=[[0, .5], [8, 1], [100, 1.02]], fade_in=0, fade_out=26, angle=20),
        decal('Goo stain', 'T_SoftCircle', (200, 40, 60, 150), 3.0, life=56, delay=7, blend='Blend', position=[0, .04, 0],
              size_curve=[[0, .3], [10, 1], [100, 1.05]], fade_in=0, fade_out=30),
        shadow('Dark backing', (50, 14, 18, 150), 5.0, life=20, delay=6, position=[0, Y, 0]),
        glow('Swell', (255, 120, 140, 200), 1.6, life=6, size_curve=[[0, .5], [100, 1.2]], fade_in=2, fade_out=1, position=[0, Y, 0]),
        flash('Detonation flash', white, 6, life=3, delay=6, position=[0, Y, 0]),
        glow('Hot core', (255, 200, 150, 200), 3.0, life=5, delay=6, emissive=1.3, position=[0, Y, 0]),
        billow('Smoke billow', [(0, (120, 90, 95, 0)), (20, (140, 120, 122, 230)), (60, (110, 100, 104, 200)), (100, (75, 72, 78, 0))],
               size=[2.0, 3.6], life=[44, 52], count=4, delay=11, interval=2, blend='Blend',
               flipbook=dict(x=4, y=4, frame_length=5, loop='Once'), spawn=dict(shape='Sphere', radius=[.2, .8]),
               velocity=[0, [.016, .03], 0], spin=[0, 0, [-.4, .4]], fade_out=8, position=[0, Y, 0]),
        billow('Fireball', [(0, (255, 220, 190, 255)), (12, orange), (40, (240, 70, 60, 240)), (75, (170, 30, 40, 200)), (100, (60, 10, 15, 0))],
               size=[1.6, 3.2], life=[22, 30], count=3, delay=5, interval=1, spawn=dict(shape='Sphere', radius=[.2, .9]),
               velocity=[0, [.006, .018], 0], spin=[0, 0, [-.8, .8]], emissive=.85, position=[0, Y, 0],
               alpha_texture='T_NoiseTile01', cutoff=dict(start=0, end=.8, easing='Linear'), alpha_scroll=[.018, -.01],
               edge=dict(color=[255, 70, 60, 255], threshold=.05, scaling=2)),
        tilted_ring('Shock ring', (255, 170, 160, 170), 3.4, life=14, delay=6, thickness=.25, tilt=(-90, 0, 0), position=[0, .15, 0]),
        motes('Goo droplets', 14, pink, color_end=red, life=(26, 36), distance=(1.0, 2.6), delay=6, rise=-.0025,
              radius=(.2, .6), position=[0, Y, 0]) | dict(collide=dict(height=.02)),
        *spark_burst('Sparks', 16, white, (255, 80, 40, 255), distance=(1.4, 3.2), life=(16, 30), length=(.45, 1.0),
                     delay=6, gravity=.0012, floor=.02),
        smoke('Ground dust', (170, 150, 140, 170), count=8, size=(.6, .9), grow=1.8, life=(22, 28), delay=8,
              spawn=dict(shape='Circle', radius=[.8, 1.3], rotate=True, division=8),
              travel=dict(end=[[1.2, 2.0], 0, 0], easing='EaseOutCubic'), rise=.0001, position=[0, .2, 0]),
        motes('Rising embers', 12, orange, color_end=(255, 30, 40, 255), life=(28, 44), distance=(.6, 1.8), delay=7,
              rise=.0006, radius=(.2, .8), position=[0, Y, 0]),
    ], attach='ground', peak=.1, impact=1, light=(1, .5, .5), delivery=dict(kind='area'),
       design='The slime swells pink, a white detonation, a rose-orange fireball that rolls and cools into grey smoke, a flat shock ring, pink goo droplets that rain down, sparks, a dust roll and a scorch with a goo stain.')
