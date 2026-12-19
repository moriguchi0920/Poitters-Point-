"""VFX_PP_Endure: the ninja's headband passive survives a fatal hit with 1 HP (PoittersPoint). Origin at the body centre."""
from vfxkit.primitives import *


def recipe():
    red = (255, 60, 50, 255); hot = (255, 220, 190, 255)
    return effect('PP_Endure', 'Hang On', 'hit', 'fire', .9, [
        flash('Grit flash', hot, 3.6, life=4, delay=0),
        shell('Will burst', (255, 90, 70, 210), 1.6, life=14, delay=1),
        tilted_ring('Will ring', red, 2.2, life=16, delay=1, thickness=.2, tilt=(0, 0, 0)),
        wisps('Flare strokes', red, 1.4, count=4, width=.4, sweep=(40, 160), life=20, delay=2),
        motes('Sparks rising', 14, (255, 130, 90, 255), color_end=fade(red), life=(26, 40), distance=(.4, 1.2), delay=2, rise=.0012),
    ], attach='body', peak=.02, impact=.5, light=(1, .3, .3), delivery=SELF,
       design='A hot flash and a red burst of will around the body, broken red flare strokes and rising sparks: refused to fall.')
