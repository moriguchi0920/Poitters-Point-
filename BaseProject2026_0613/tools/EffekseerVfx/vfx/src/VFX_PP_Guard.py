"""VFX_PP_Guard: the knight's damage-cut passive softens a hit (PoittersPoint). Origin at the body centre, +Z faces the attacker."""
from vfxkit.primitives import *


def recipe():
    blue = (120, 190, 255, 230); pale = (220, 240, 255, 255)
    return effect('PP_Guard', 'Knight Guard', 'status', 'ice', .5, [
        sprite('Guard plate', 'T_Rune02', blue, delay=0, life=18, size=2.0, size_curve=[[0, .6], [20, 1.05], [100, 1]],
               billboard='Fixed', fade_in=0, fade_out=8, emissive=1.3, position=[0, 0, .5]),
        shell('Guard shell', (150, 205, 255, 190), 1.6, life=12, delay=0),
        flash('Deflect glint', pale, 1.6, life=4, delay=1, position=[0, 0, .55]),
        radial_sparks('Deflect sparks', 8, pale, color_end=fade(blue), life=(8, 14), length=(.25, .5), width=.04, delay=1,
                      **spray([[-1.2, 1.2], [-.4, 1.0], [.6, 1.4]])),
    ], attach='body', peak=.02, impact=.2, light=(.6, .8, 1), delivery=SELF,
       design='A blue crest flashes in front of the knight inside a thin shell, a glint and short sparks glance off.')
