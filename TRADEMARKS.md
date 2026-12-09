# Names and artwork: QuasiPC, QuasiOS and the rest of the brand

The **code** of this project is free to use, change, share and sell under the
Apache License 2.0 (see `LICENSE`).

The **names** and the **artwork** listed below are **not** under the Apache
License (Apache 2.0, section 6, does not grant trademarks; the artwork is
excluded here). They belong to Zapirio:

- Copyright (c) 2026 Zapirio. All rights reserved.
- Free for personal and non-commercial use (below).
- **Any commercial use needs a commercial license: contact Zapirio first.**

## The names

**QuasiPC**, **QuasiOS**, **QuasiOS-BT**, **QuasiPets**, **DogC**,
**QuasiLink**, **Zapirio**, their logos, and names that look like them.

## The artwork

| What | Files |
|---|---|
| The QuasiOS intro logos built into the firmware | the drawings made by `src/logo.h` |
| The browser icons (the rune Q) | `assets/icons/` and the copy built into the firmware, `src/gz/icons.h` |
| The intro logos on the microSD | `sd-card/.sys/logos/*.qlg` and their e-ink versions `sd-card/.sys/eink/`, their designs in `tools/logos/scenes.py`, the previews in `tools/logos/preview/` |
| The QuasiPets characters (and DogC) | the drawings in `tools/pets/sprites.py`, `examples/pets/*/sprite.txt`, and the drawings inside `src/pets_data.h` |

The code around them stays Apache 2.0: the `.qlg` format and `tools/logos/qlg.py`,
`make_logos.py`, `make_pets.py`, the pet engine (`src/pets.h`), the species
rules (`pet.json`), the animations drawn by code (`src/anims.h`, the games),
and the examples in `examples/script-apps/` (icons included: copy them freely).

## Free, without asking

- Build and run the official firmware, names and artwork included, on your own
  boards, for yourself, your family, school, club or non-profit.
- Share the **unchanged** project (this repository) for non-commercial purposes.
- Show and talk about it: articles, videos, reviews, tutorials, lessons,
  screenshots.
- Say, in plain text, that your product, app or device **works with QuasiPC**
  or is **an app for QuasiOS** (describing compatibility; the logos and any
  "compatible" badge need a license).
- Use the unchanged libraries `extras/QuasiLink` and `extras/NasLogger` in your
  own products, commercial ones included (they are code: Apache 2.0).

## Needs a commercial license from Zapirio

- Selling, renting or giving away as part of a business **boards, kits or
  devices with the names or the artwork** on them or in their firmware,
  including the **unchanged official firmware**.
- Using the names or the artwork in a product name, packaging, store page,
  advertising, or a paid service.
- Selling or relicensing the artwork itself, or using it in another product.

## Your own version, without a license

The code is yours to use under Apache 2.0, also commercially, if you **remove
the names and the artwork**:

- Give your version **its own name** (not QuasiPC / QuasiOS, nor anything that
  looks like them) and **your own logos and characters**.
- Keep the `NOTICE` file (the Apache License asks for it). Saying where it
  comes from is welcome: *"based on QuasiPC by Zapirio"*, with a link.

Nothing here limits changing, rebuilding or relinking the firmware (the
LGPL of the Arduino core, `THIRD_PARTY_NOTICES.md`): it only covers the names
and the artwork.

## Never

- Present a changed or different product as the official QuasiPC / QuasiOS, or
  as made or approved by Zapirio.
- Use the names or logos in domain names, app stores or social accounts that
  look official.
- Use them for malware, scams, phishing, hateful or illegal content, or anything
  that would harm the project's reputation.

## Contributing artwork

New logos, characters or other artwork sent to this project are accepted only
if their author gives Zapirio the rights to use and license them, commercially
included (say so in the pull request). Code contributions are under Apache 2.0
as usual.

## Contact

Commercial licenses, questions and permissions: https://www.zapirio.com, or
open an issue on the project's GitHub.

## A kind request (not an obligation)

The official firmware has **Shop** and **Donate** buttons: they keep the project
going. If your version is based on QuasiPC, please keep a link to the original
project, its shop and its donations page.
