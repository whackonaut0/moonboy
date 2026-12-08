# The Moonboy palette library

Moonboy has exactly **50 palettes**. Each palette has **5 colours** (shade 1 to 5) plus **transparency** (shade 0).
Every tile, sprite, shape and piece of text on screen is drawn with one of these 50 palettes. Games cannot define any other colours.

Inside each palette the colours run from dark to light, so **shade 1 is the darkest and shade 5 the lightest**.
Two palettes are the exception and keep the order their artist chose (marked "artist order" below). The order can also differ
from the order a palette is shown where it was first published.

| # | Name | Author | Shade 1 | Shade 2 | Shade 3 | Shade 4 | Shade 5 |
|---|------|--------|---------|---------|---------|---------|---------|
| 0 | Sadness | finn | `2e364d` | `425d87` | `7d95de` | `ddc8f9` | `fbfef9` |
| 1 | A Blood-Steeped Corridor (artist order) | Polyducks | `17152e` | `3c566c` | `84aea4` | `d4e2cc` | `e43254` |
| 2 | Ink | AprilSundae | `1f1f29` | `413a42` | `596070` | `96a2b3` | `eaf0d8` |
| 3 | Late Night Bath (artist order) | sukinapan | `282d3c` | `5b5d70` | `74838c` | `f69197` | `ffc4b8` |
| 4 | Detective Bass | That Worm | `160402` | `4c3012` | `585931` | `b1954c` | `efd98b` |
| 5 | Torchflame | MirruTatep | `8d2207` | `bf400d` | `e56f15` | `eda94a` | `f4db6c` |
| 6 | Soft Gameboy | MirruTatep | `174f39` | `4e8433` | `98b253` | `c2d97d` | `eefab3` |
| 7 | Rough Seas | MirruTatep | `2c476d` | `4060ba` | `808fb3` | `9cbae3` | `dee7ed` |
| 8 | Red Velvet | MirruTatep | `470613` | `7c0e19` | `ba2e26` | `e0ac85` | `f3ddb9` |
| 9 | Piggy Pink | MirruTatep | `b2154e` | `e13778` | `f075ac` | `f9aadd` | `feecfa` |
| 10 | Neapolitan5 | MirruTatep | `4a1d11` | `882b33` | `d2516d` | `d09d8a` | `ecd4bb` |
| 11 | Molten5 | MirruTatep | `32151b` | `592b26` | `9f2d23` | `d95926` | `f39344` |
| 12 | Graceful Lich | MirruTatep | `0a415c` | `148190` | `20c5b8` | `72eecf` | `f1f8b4` |
| 13 | Emerald Vision | MirruTatep | `13260d` | `0f540d` | `158425` | `1abc68` | `19e697` |
| 14 | Birdbath | MirruTatep | `1b2546` | `4b515d` | `787d87` | `8dacc8` | `bddeef` |
| 15 | Rose Gold | MirruTatep | `753a33` | `aa5750` | `c67a76` | `e5a9a9` | `f9cdcd` |
| 16 | Merlot | MirruTatep | `26030c` | `580416` | `8a0f1f` | `d84b73` | `efcdd9` |
| 17 | Urban Haze | MirruTatep | `323120` | `727335` | `abb045` | `c2db75` | `d1f5c2` |
| 18 | PB and J | MirruTatep | `580a5c` | `8d1c7a` | `b45b27` | `db8951` | `eabe7b` |
| 19 | Evil Curse | MirruTatep | `550c49` | `69247b` | `76499c` | `847b9d` | `a19dbe` |
| 20 | Mana Rift | MirruTatep | `13234e` | `263997` | `5760c7` | `968fcc` | `c5bde5` |
| 21 | Orange Dreamsicle | MirruTatep | `bd429c` | `da6849` | `e7a073` | `f3c4a0` | `fbefe0` |
| 22 | Firecracker | MirruTatep | `2b4882` | `793ba5` | `dc4149` | `f4a58a` | `fee8d7` |
| 23 | Marsh Madness | MirruTatep | `1c312c` | `365940` | `757e4e` | `9a936a` | `b7a98a` |
| 24 | Melon Mix | MirruTatep | `723168` | `b45322` | `ca8a49` | `b8d874` | `b6e9a5` |
| 25 | Tsunami | MirruTatep | `161e3c` | `274768` | `368696` | `6ab9b9` | `9deccf` |
| 26 | Creamy | MirruTatep | `d28f79` | `ebbe9e` | `f5d9b2` | `fbedd0` | `fefaf1` |
| 27 | Sashimi | MirruTatep | `804776` | `c15c80` | `dd8d9a` | `c7c6c1` | `ededde` |
| 28 | Nature's Grasp | MirruTatep | `2f2839` | `503f35` | `416c3d` | `578943` | `6faa50` |
| 29 | Stratus | MirruTatep | `67659a` | `7d98bf` | `a8cde6` | `c8e4e9` | `e7f4e7` |
| 30 | Nectar Jackpot | MirruTatep | `880c31` | `b94213` | `e6992d` | `f0c66a` | `f9fac7` |
| 31 | Lavender Bliss | MirruTatep | `90519a` | `ae72c5` | `b799e1` | `c7bce7` | `e9e7f8` |
| 32 | Illumination | MirruTatep | `20172b` | `544158` | `807283` | `e7c488` | `f0f2ca` |
| 33 | Toxic Slime | MirruTatep | `1b4b4a` | `257450` | `30ab57` | `5bdc70` | `a5eea7` |
| 34 | Berry Jam | MirruTatep | `481a19` | `982536` | `db2964` | `e75fa8` | `f7b1f1` |
| 35 | Sweet Dreams | MirruTatep | `1d2062` | `602bca` | `b47dde` | `e6b1f2` | `fbf3df` |
| 36 | Eerie Glow | MirruTatep | `1e1e25` | `40434f` | `55646d` | `85ada9` | `a9d6ba` |
| 37 | Black Cherry | MirruTatep | `2b1225` | `521935` | `7a1f3a` | `b12f3a` | `d95d45` |
| 38 | Wetland | MirruTatep | `123c45` | `2a7a64` | `40b56f` | `a9c1ac` | `d4f5c6` |
| 39 | Goldrush | MirruTatep | `521931` | `8f5132` | `ca9a2b` | `e6c45b` | `fcefb0` |
| 40 | Elixir | MirruTatep | `430f40` | `733060` | `9c4ab5` | `b185d1` | `d3c8ef` |
| 41 | Gargoyle | MirruTatep | `3c1020` | `5e3e60` | `736f80` | `9c9086` | `d1cbb8` |
| 42 | Armageddon | MirruTatep | `44131e` | `8a4119` | `ce4536` | `e48d62` | `fdd19b` |
| 43 | Emerald Eden | MirruTatep | `301a47` | `3d7f34` | `5fcc28` | `b3e76e` | `f5fbd5` |
| 44 | Dustbowl | MirruTatep | `2a3032` | `516763` | `90876f` | `b9a983` | `dbcfb3` |
| 45 | Permafrost | Moonboy project | `1b2a3d` | `33556e` | `6293a8` | `a8cfd9` | `e4f4f7` |
| 46 | Obsidian | Moonboy project | `141012` | `361d1d` | `6e2b1f` | `b54b22` | `f09a4a` |
| 47 | Deep Trench | Moonboy project | `040d1a` | `0e2b42` | `1b5569` | `33929b` | `8fd6cf` |
| 48 | Static Shock | Moonboy project | `19122e` | `3b2461` | `6d4593` | `c0a83a` | `f7f27a` |
| 49 | Venom | Moonboy project | `101c12` | `244022` | `46752c` | `86b033` | `d6e85c` |

Palette 0 is the default system palette (the home screen uses it until the player changes the theme in Settings).

## Credits

Each palette belongs to the author named in the table. The same names appear in the console under Settings > CREDITS,
where every name is drawn in its own palette.

The list was supplied by the console's owner on 2026-11-30 and may still change.

