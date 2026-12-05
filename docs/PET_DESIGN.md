# QuasiPets: design

Status: **built** (2026-11-28): engine (`src/pets.h`), phone page
(`src/pets_html.h`), the board's screen, the 9 species, DogC with the
`STATUS` message (docs/DEVICE_API.md). Tested on the board through the serial
console (`pet ...`); the phone page and the screen scenes still need a look.
Numbers (rates, effects) are first guesses, to be tuned by playing.

**The player sees only the bars and the mood.** Every number in this document
(effects, rates, perks) is hidden: it is found out by playing, or by reading
the code and the species files.

---

## 1. Goal

A digital pet, between a classic virtual-pet toy and a desk buddy, living in QuasiPC.
- Up to **3 pets**. Slot 1 is always **DogC**; the other two hatch from eggs
  the user chooses. One pet per species.
- **Light**: it runs *inside the NAS* (the only feature that does), so the NAS
  stays on while the pets live.
- **Screen optional**: without the LCD the pets live on the phone; with it, the
  board's idle screen can show one pet (chosen by the user) instead of the
  CPU/RAM/SD pages.
- DogC is the showcase of the paid DogC device (a separate, closed
  project): in QuasiPC it is free to look at, and comes alive when a real
  DogC is paired.

## 2. Where it runs

| | |
|---|---|
| Phone | NAS page -> **Apps** -> the **QuasiPets** tile (Games) -> its page `/pets` (the NAS keeps running). A red dot on the Apps button when a pet needs something. |
| Screen | On the pet's page: "Show on the board's screen". The chosen pet's scenes replace the spec pages (the network page still shows for 7 s when a device joins). |
| Engine | Firmware (`pets.h`, in the NAS): bars, time, sleep, death, ghost, saving. |
| Species | microSD: `/.sys/pets/species/<id>/` (rules + drawings), so anyone can make a new animal from the models. |
| DogC | Firmware only, settings in the internal memory (NVS): it can't be changed from the card. |
| Saves | microSD `/.sys/pets/save.json` (DogC's link: NVS). |

RAM: ~10-20 KB (the engine, one sprite sheet in use). Flash: ~60-100 KB
(engine, page, DogC's drawings). The species' drawings live on the card.

## 3. Slots and eggs

- Slot 1: DogC, always there, always first, can't be removed.
- Slots 2 and 3: an egg chosen among **dinosaur, cat, bee, horse, monkey,
  shark, spider, bird, robot** (plus custom species found on the card).
  One of each species.
- **Freeing a slot**: only a **ghost** or the **robot** can be released.
  (A living animal can't be thrown away: it must be cared for, or die.)
- Growth: **egg** (hatches after **1 minute**) -> **baby** -> **adult**, after a
  time that depends on the species (minutes awake, board on): robot and
  DogC are born adult, the bee grows up in 1 minute, spider and bird 24 h,
  cat and monkey 48 h, dinosaur 72 h, shark 96 h, horse **720 h**.
  Babies get hungry faster and get sick more easily (x1.3).

## 4. Time

- Time passes **only while the board is on and the pet is awake**.
- **Asleep = frozen**: no bar moves except energy, which comes back
  (+25/hour). Sleeping pets stay asleep until woken, except the cat (wakes up
  alone at full energy).
- **DogC**: time passes, with no consequences.
- The engine ticks once a minute; state is saved to the card every 10 minutes
  and after every action (at most a few minutes lost at a power cut, and the
  card is not worn out).

## 5. Bars (0-100)

| Bar | 100 means | Goes down by itself (awake, per hour) |
|---|---|---|
| **Food** | full (the "hunger" bar, shown so that full = good) | 6 |
| **Happiness** | happy | 5 |
| **Energy** | rested | 4 |
| **Cleanliness** | clean | 3 |
| **Health** | healthy | 0, but see below |

Health:
- -4/hour for each other bar under 20;
- -10/hour while Food is 0 (starving);
- +1/hour when all the others are over 50.

**Death**: Health reaches 0 -> the pet becomes a **ghost** ("starved" or "sick"
is remembered).

**Ghost**: only the Happiness bar; it can't die; actions: play, belly rub,
talk; it **stays until it is released** (frees the slot).

**Mood** (shown under the name, in this order): hatching, ghost / happy ghost /
lonely ghost, sleeping, sick, starving, hungry, made a mess, dirty, tired,
sad, rusty (the robot), happy, fine.

**Random events** (about once every 2-3 hours awake, written in the diary):
found a shiny pebble, caught a cold, chased its own tail, rolled in the mud,
found a snack, got scared by a noise, and one per species (the bee visits a
flower, the shark catches a fish, the robot finds a loose screw or has a short
circuit, the cat knocks a glass off the table, the monkey steals a banana, the
bird sings, the spider spins a web, the horse wants attention...).

## 6. What can be given and done (base effects)

Effects are added to the bars. Species change them (section 7).

**Drinks**

| | Food | Happy | Energy | Clean | Health |
|---|---|---|---|---|---|
| Water | +5 | | | | +3 |
| Coffee | | | +25 | | -3 |
| Beer | | +10 | -5 | | -8 |
| Whiskey | | +15 | -10 | | -15 |

**Food**

| | Food | Happy | Energy | Clean | Health |
|---|---|---|---|---|---|
| Meat | +35 | | | | +2 |
| Cereals | +25 | | | | +1 |
| Bread | +20 | | | | |
| Birdseed | +15 | | | | |
| Banana | +20 | +5 | | | |
| Fruit | +20 | | | | +3 |

**Actions**

| | Effect |
|---|---|
| Play | Happy +20, Energy -15, Food -5 |
| Brush | Clean +15, Happy +5 |
| Belly rub | Happy +15 |
| Clean the litter | Clean +25, Health +2 (only when there is a mess) |
| Medicine | Health +30 when under 60; otherwise Health -10 (too much) |
| Vitamins *(new)* | Health +8 (at most twice a day) |
| Bath | Clean +40, Happy -5 |
| Cigarette | Health -20, Happy +5 |
| Punish | Happy -25 |
| Wake up | ends the sleep |
| Put to sleep | starts the sleep (refused when Energy > 80: "not tired") |
| Rename *(new)* | |

**Mess** *(new)*: after eating, the pet sometimes makes a mess (litter, a
puddle...): Cleanliness goes down faster until it is cleaned.

**Too much of a good thing**: the same food or drink 3 times in an hour gives
half; a 4th time Happy -5 ("bored of it").

## 7. Species (the perks are hidden: only in the files)

| Species | Perks |
|---|---|
| **Dinosaur** | Plays alone (the existing dino game scene on the screen): **Happy never under 70**. Tough: Health damage x0.5. |
| **Cat** | **Wakes up by itself** at full energy. Bath: Happy -20. Meat x1.5. |
| **Bee** | **Feeds itself** (flower to flower): **Food never under 60**. **Energy never under 70** (nectar). Meat: refuses. |
| **Horse** | Needs lots of attention: **all bad effects x2, all good effects x0.5**. Best drawings and animations, on the board's screen only (the phone shows it like the others). Meat: Health -10. |
| **Monkey** | Play and belly rub **x2**; coffee energy **x2**; banana food **x2**. |
| **Shark** | **Feeds itself** (always hunting): Food never under 60. **Never drinks** (refuses every drink). Meat x2. |
| **Spider** | The toughest: Food goes down x0.5, Health damage x0.5. |
| **Bird** | Birdseed **x2**. Sings: Happiness goes down x0.7. Cigarette x2 bad. |
| **Robot** | **No Food bar**: can't starve. Needs "lubrication": Health -3/hour unless it had beer or whiskey in the last 12 hours. **Alcohol is good**: beer Health +10, whiskey Health +15. **Smokes happily**: cigarette Health +5, Happy +10. Water: Health -5 (rust). Food: refuses. Can be **released** at any time. |
| **DogC** | **Can't die**, no bars with consequences. Shows the paired DogC device's status (section 9). |

## 8. Drawings

- Pixel art, own designs, **32x32** with 16 colours per species (the horse:
  48x48 and more frames, on the board's screen only).
- Scenes per species: idle (2-4 frames), eat, drink, sleep, play, happy, sad,
  sick, dirty, dead -> ghost. Plus the egg (wobbles, cracks) and the ghost.
- The phone draws the same sprites, scaled up, on a canvas.
- On the screen: the pet in its little scene + one line (its name, or what it
  needs: "hungry!", "zzz").

Characters are original: the robot has the attitude of a cartoon robot that
loves beer and cigars, but its own look; DogC's scenes are its own:
sniffing the ground and an own "hunting in the bushes" scene in a retro style.

## 9. DogC

- **Without a device**: a locked egg with a teaser animation and a discreet
  "Get a DogC" link to the shop.
- **Pairing**: QuasiPC already is an **ESP-NOW server** for other boards
  (`nas_espnow.h`, `nas_devices.h`, protocol in `nas_link_proto.h`, shared
  with the DogC project): PIN pairing, X25519 key exchange, AES-GCM, logs
  and files kept in `/.sys/devices/<name>/`.
- **The pet**: the user picks **one** of the paired DogC boards to be the pet
  (several devices can be paired, only one is the pet). "Reset" unlinks it, to
  pick another one. The choice is kept in NVS (internal), never on the card.
- **Status**: one new frame type in the shared protocol, `T_STATUS` (state:
  guarding / sniffing / checking / alert..., plus a short text), sent by the
  device when its state changes. Needs the DogC project's files: **done
  last**.
- **Online / unreachable**: the only two states shown. QuasiPC checks by
  itself: ESP-NOW ping (4 tries, 8 s apart), then HTTP as a backup (twice,
  30 s apart); see docs/DEVICE_API.md. The device's own state (guarding,
  sniffing...) only picks the animation; unreachable = DogC lying still.
- Scenes: sniffing (DogC with its nose on the ground, the ground scrolling),
  guarding, checking (a scan), and a retro "hunting in the bushes" scene.

## 10. Files

```
firmware:   src/pets.h (engine, DogC), src/pets_html.h (phone page)
microSD:    /.sys/pets/species/<id>/pet.json      rules (section 11)
            /.sys/pets/species/<id>/sprites.bin   drawings (section 8)
            /.sys/pets/save.json                  the pets (slots 2 and 3, ghosts)
NVS:        "pets": DogC's link, the pet shown on the screen
```
The firmware puts the 9 species on the card the first time (from a copy
inside the firmware, or with an installer like the script apps), and never
overwrites a species folder that already exists (custom species stay).

## 11. pet.json (the rules of a species)

```json
{
  "id": "monkey", "name": "Monkey", "version": 1,
  "decay":   { "food": 1, "happy": 1, "energy": 1, "clean": 1 },
  "min":     { "happy": 0, "energy": 0, "food": 0 },
  "damage":  1,
  "good": 1, "bad": 1,
  "flags":   ["wakes-alone", "no-drink", "no-food-bar", "needs-oil", "releasable"],
  "effects": {
    "banana":    { "food": "x2" },
    "play":      { "happy": "x2" },
    "belly-rub": { "happy": "x2" },
    "coffee":    { "energy": "x2" },
    "meat":      "refuse"
  }
}
```
`decay` and `damage` multiply the base rates; `min` keeps a bar from going
lower; `good`/`bad` multiply every positive/negative effect (the horse:
0.5/2); `effects` changes single items: a number replaces it, "x2" multiplies,
"refuse" means the pet won't take it. Unknown keys are ignored, so a custom
species from a newer version still loads.

## 12. Steps

1. Engine, phone page, screen mode, 2-3 species to test the rules.
2. All the species' drawings, the ghost, the eggs, the horse's screen scenes.
3. DogC: the locked egg now; the status frame and the scenes with the
   DogC project's files.

## 13. Making a new species

Copy a folder of `examples/pets/` (the same files the board puts in
`/.sys/pets/species/`), change the `id` (2-16 lowercase letters, digits, `-`)
and the folder name, the rules in `pet.json` (section 11; `"adult"` = minutes
awake before growing up) and the drawing in `sprite.txt`:

```
size 16 16                  up to 24 x 24
color k 2a1a10              one character per colour, up to 15
color e 205020 eye          "eye": closed while the pet sleeps
frame                       2 to 4 frames
................            "." = transparent
...
```
Copy the folder into `/.sys/pets/species/` on the microSD: the new egg shows
up in the egg list. The built-in species are regenerated from
`tools/pets/sprites.py` with `tools/pets/make_pets.py`.

The drawings of the built-in species (and DogC's) are © Zapirio, all rights
reserved, not under the Apache License (`TRADEMARKS.md`): change them freely
for yourself; a species you share or sell needs **your own drawing**. The
format, the rules in `pet.json` and the engine are Apache 2.0.

## 14. Serial console (testing)

`pet` (the pets), `pet hatch <slot> <species>`, `pet do <slot> <item>`,
`pet time <minutes>` (time passes at once), `pet screen <slot>`,
`pet release <slot>`.
