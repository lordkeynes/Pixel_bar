# Pixel Bar — App Store listing

Everything here is ready to upload. **Nothing has been published** — see
"How to publish" at the bottom; that step needs your login and your say-so.

## Facts

| Field | Value |
|---|---|
| Name | Pixel Bar |
| Author | Keynes |
| Version | 1.0.0 |
| UUID | `c166d08b-5d6b-4cdc-8f23-2c019a019e1e` |
| Platforms | emery (Pebble Time 2 / Core Time 2, 200×228)<br>basalt (Pebble Time / Time Steel, 144×168)<br>gabbro (round, 260×260) |
| Type | Watchface |
| Capabilities | location, configurable |
| File | `pixel-bar-1.0.0.pbw` |

## Suggested category

**Daily** — an everyday watchface with weather.

## Short description (one-liner)

> A neighbourhood bar on your wrist that fills up on the nights everyone goes
> out — Blackout Wednesday, St. Patrick's and New Year's Eve are wall to wall.

## Long description

> Pixel Bar puts the inside of a bar on your watch: a back bar of lit bottles,
> a neon sign and a big TV, a bartender working the rail, a row of
> stools and the crowd in front of them.
>
> The crowd keeps real hours. The doors open at eleven, the room builds through
> the evening, peaks around eleven at night and empties at two, with LAST CALL
> on the sign for the final half hour. A Tuesday is a handful of regulars; a
> Saturday is busy; January is quieter, December busier, and a rainy night
> keeps some people at home.
>
> And it knows the big nights. Blackout Wednesday before Thanksgiving,
> St. Patrick's Day (open at eight in the morning) and New Year's Eve are
> packed to the walls. SantaCon fills with Santa hats, St. Patrick's with green
> top hats, Halloween with witches; the Super Bowl crowd wears jerseys, Mardi
> Gras wears beads, and at midnight on New Year's Eve the ball drops on the TV,
> everyone raises a glass and confetti comes down. Christmas, Thanksgiving and
> Easter are quiet, with a yule log on the TV.
>
> The TV keeps up with the sports calendar. It shows football from September
> to the Super Bowl, baseball through the summer and into October, and the NBA
> and NHL through the winter. It has European soccer on weekend mornings and
> the World Cup while it's on. On their days it carries the Daytona 500, the
> Masters, March Madness, the Kentucky Derby and the Indy 500. Each sport has
> its own picture and a score bug that climbs through the game.
>
> Time, date, battery and temperature are on screen at all times, with how full
> the bar is right now and when tonight peaks along the bottom. Settings for
> units, 12/24-hour, ZIP code or GPS, which readouts to show, and whether to
> dress the room for holidays are on your phone.

## Assets

- `store/emery/`, `store/basalt/`, `store/gabbro/` — `01_friday`,
  `03_blackout`, `05_nye`, `08_closed`, `12_worldcup`, `16_indy500` at
  each platform's native size
- `store/icon_48x48.png`, `icon_80x80.png`, `icon_144x144.png` — store icons,
  built from the drawn 25×25 mark by the shared `make_icons.py`'s `build()`
- `store/menu_icon_25x25.png` — the mark already embedded in the .pbw
- `store/banner_720x320.png` — wide listing banner, from the shared
  `make_banner.py`

**The screenshots are host renders, not emulator captures** (see the README:
the emulator could not be driven in the build environment, and the big nights
cannot be reached on its clock anyway). The room is pixel-exact; the clock,
status plate and bottom row are lettered in DejaVu instead of the watch's
LECO and Gothic fonts. Re-shoot on a watch or a working emulator before
uploading if the typography matters for the listing.

## Release notes

> **1.0.0** — First release: emery, basalt and gabbro, each with its own
> hand-tuned layout.

## How to publish

Requires a browser sign-in, and it puts the watchface out publicly — so run it
yourself when you're ready:

```bash
cd path/to/pixel-bar
pebble login          # one-time, opens a browser
pebble publish        # interactive: prompts for name, description, category, art
```
