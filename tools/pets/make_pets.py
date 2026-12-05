# Makes the QuasiPets species files from sprites.py + the rules below:
#   examples/pets/<id>/pet.json + sprite.txt   (what goes on the microSD, also a model for new species)
#   src/pets_data.h                            (the same, inside the firmware: written to the card
#                                               when a species folder is missing; egg, ghost and
#                                               DogC stay only in the firmware)
# Run:  python3 tools/pets/make_pets.py
import json, os, sys
sys.path.insert(0, os.path.dirname(__file__))
import sprites

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# The species' rules (hidden from the player: they find out by playing).
# adult = minutes awake before growing up (0 = born adult). See docs/PET_DESIGN.md.
RULES = {
  'dino':   {'name': 'Dinosaur', 'adult': 4320, 'min': {'happy': 70}, 'damage': 0.5, 'effects': {'meat': {'food': 'x1.5'}}},
  'cat':    {'name': 'Cat', 'adult': 2880, 'flags': ['wakes-alone'], 'effects': {'bath': {'happy': -20}, 'meat': {'food': 'x1.5'}}},
  'bee':    {'name': 'Bee', 'adult': 1, 'min': {'food': 60, 'energy': 70}, 'effects': {'meat': 'refuse', 'whiskey': 'refuse'}},
  'horse':  {'name': 'Horse', 'adult': 43200, 'good': 0.5, 'bad': 2, 'flags': ['fancy'], 'effects': {'meat': {'health': -10}, 'cereals': {'food': 'x1.5'}}},
  'monkey': {'name': 'Monkey', 'adult': 2880, 'effects': {'play': {'happy': 'x2'}, 'belly-rub': {'happy': 'x2'}, 'coffee': {'energy': 'x2'}, 'banana': {'food': 'x2'}}},
  'shark':  {'name': 'Shark', 'adult': 5760, 'min': {'food': 60}, 'flags': ['no-drink'], 'effects': {'meat': {'food': 'x2'}, 'bath': {'happy': 15}}},
  'spider': {'name': 'Spider', 'adult': 1440, 'decay': {'food': 0.5}, 'damage': 0.5},
  'bird':   {'name': 'Bird', 'adult': 1440, 'decay': {'happy': 0.7}, 'effects': {'birdseed': {'food': 'x2'}, 'cigarette': {'health': 'x2'}}},
  'robot':  {'name': 'Robot', 'adult': 0, 'flags': ['no-food-bar', 'needs-oil', 'releasable'],
             'effects': {'beer': {'health': 10, 'energy': 5}, 'whiskey': {'health': 15}, 'cigarette': {'health': 5, 'happy': 10},
                         'water': {'health': -5}, 'bath': {'health': -10, 'clean': 30}}},
}
BUILTIN_ONLY = ['egg', 'ghost', 'dogc']

def sprite_txt(key):
    pal, *frames = sprites.S[key]
    h, w = len(frames[0]), len(frames[0][0])
    out = ['# QuasiPets drawing: one character per pixel, "." = transparent.',
           '# (c) 2026 Zapirio, all rights reserved: not under the Apache License (TRADEMARKS.md).',
           '# color <char> <rrggbb> [eye]   ("eye": closed while the pet sleeps)', 'size %d %d' % (w, h)]
    for c, v in pal.items():
        rgb, _, role = v.partition(':')
        out.append('color %s %s%s' % (c, rgb, ' eye' if role == 'eye' else ''))
    for f in frames:
        out.append('frame')
        out += f
    return '\n'.join(out) + '\n'

def pet_json(key):
    r = dict(RULES[key])
    o = {'id': key, 'name': r.pop('name'), 'version': 1}
    o.update(r)
    return json.dumps(o, indent=2) + '\n'

def cstr(name, text):
    return 'static const char %s[] PROGMEM = R"PET(%s)PET";\n' % (name, text)

h = ['// Made by tools/pets/make_pets.py from tools/pets/sprites.py: do not edit by hand.',
     '// The species QuasiPets puts on the microSD (/.sys/pets/species/<id>/) when missing,',
     '// and the drawings that stay in the firmware (egg, ghost, DogC).',
     '// The drawings are (c) 2026 Zapirio, all rights reserved: NOT under the Apache License',
     '// (free for personal and non-commercial use; commercial use needs a license, TRADEMARKS.md).',
     '#pragma once', '']
for k in RULES:
    d = os.path.join(ROOT, 'examples', 'pets', k)
    os.makedirs(d, exist_ok=True)
    open(os.path.join(d, 'pet.json'), 'w').write(pet_json(k))
    open(os.path.join(d, 'sprite.txt'), 'w').write(sprite_txt(k))
    h.append(cstr('SP_%s_JSON' % k.upper(), pet_json(k)))
    h.append(cstr('SP_%s_SPRITE' % k.upper(), sprite_txt(k)))
for k in BUILTIN_ONLY:
    h.append(cstr('SP_%s_SPRITE' % k.upper(), sprite_txt(k)))
h.append('struct BuiltinSpecies { const char *id, *json, *sprite; };')
h.append('static const BuiltinSpecies BUILTIN_SPECIES[] = {')
for k in RULES:
    h.append('  {"%s", SP_%s_JSON, SP_%s_SPRITE},' % (k, k.upper(), k.upper()))
h.append('};')
open(os.path.join(ROOT, 'src', 'pets_data.h'), 'w').write('\n'.join(h) + '\n')
print('ok:', list(RULES), '+', BUILTIN_ONLY)
