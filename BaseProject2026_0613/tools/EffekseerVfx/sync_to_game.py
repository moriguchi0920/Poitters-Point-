"""Copy the built PoittersPoint effects (vfx/effects/VFX_PP_*.efkefc) and the textures they use into data/Game/Effects.

Run after `vfx build`:  python tools/EffekseerVfx/sync_to_game.py
"""
import glob
import os
import re
import shutil

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'vfx', 'effects')
DST = os.path.normpath(os.path.join(HERE, '..', '..', 'data', 'Game', 'Effects'))

os.makedirs(os.path.join(DST, 'resources'), exist_ok=True)
needed = set()
for path in sorted(glob.glob(os.path.join(SRC, 'VFX_PP_*.efkefc'))):
    shutil.copy(path, DST)
    text = open(path, 'rb').read().decode('utf-16-le', errors='ignore')    # resource paths are stored as UTF-16
    needed |= set(re.findall(r'resources/[\w\-]+\.(?:png|efkmodel|efkmat)', text))
    print('effect  ', os.path.basename(path))
for name in sorted(needed):
    src = os.path.join(SRC, name)
    if os.path.exists(src):
        shutil.copy(src, os.path.join(DST, name))
        print('resource', name)
    else:
        print('MISSING ', name)
