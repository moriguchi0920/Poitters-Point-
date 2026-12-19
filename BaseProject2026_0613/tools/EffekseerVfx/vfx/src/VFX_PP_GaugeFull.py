"""VFX_PP_GaugeFull: looping aura while the special gauge is full (PoittersPoint). White; the game tints it per character."""
from vfxkit.primitives import *


def recipe():
    white = (255, 255, 255, 230)
    return effect('PP_GaugeFull', 'Special Ready Aura', 'status', 'holy', 1.0, [
        column('Aura column', (255, 255, 255, 190), radius=.6, height=2.4, delay=0, life=60) | dict(fade_in=18, fade_out=18),
        decal('Aura seal shade', 'T_Ring01', (255, 255, 255, 200), 1.9, life=60, delay=0, blend='Blend', position=[0, .035, 0], spin=1.2,
              fade_in=18, fade_out=18),
        decal('Aura seal', 'T_Ring01', (255, 255, 255, 220), 1.7, life=60, delay=0, position=[0, .04, 0], spin=1.2,
              fade_in=18, fade_out=18, alpha_texture='T_NoiseTile01', alpha_scroll=[.01, 0]),
        motes('Rising motes', 6, white, color_end=fade(white), life=(24, 30), distance=(.1, .3), delay=0, rise=.0016,
              radius=(.3, .6), position=[0, .2, 0]) | dict(interval=5),
    ], attach='caster_ground', peak=.1, impact=0, loop=True, delivery=SELF,
       design='A soft pillar of light and a turning ring under the feet with motes rising, looping while the special can be used.')
