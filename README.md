# Pixel Bar

A pixel-art neighbourhood-bar watchface for Pebble, sibling to Pixel Town,
Pixel City and Pixel Big Box and built on the same bones: the same status
plate, clock, settings page and Open-Meteo weather, and Pixel Town's holiday
calendar, with the inside of a bar in the frame.

    pebble build
    pebble install --emulator emery      # or basalt, or gabbro

**Targets: emery (200x228), basalt (144x168) and gabbro (260x260 round).**

![A regular Friday, Blackout Wednesday and New Year's Eve on emery](store/emery/01_friday.png)
![](store/emery/03_blackout.png)
![](store/emery/05_nye.png)
![](store/emery/08_closed.png)
![](store/emery/12_worldcup.png)
![](store/emery/16_indy500.png)

## The scene

A back bar of lit bottles on two shelves, a neon sign and a TV above them, a
bartender working the rail, a row of red stools along the counter, and the
crowd in front, seen from behind. Everyone in the room is the same 7x35px
sprite on every platform; a wider screen holds more of them rather than bigger
ones (emery 92 places, gabbro 83, basalt 54).

The crowd is the point, and it follows two things.

**The clock.** A bar night runs 6 AM to 6 AM, so 00:30 on January 1st is
still New Year's Eve. An ordinary night opens at 11, builds through the
evening, peaks at 11 PM and is shut at 2. The last half hour reads LAST CALL
on the sign.

**The calendar.** An ordinary night's peak comes from the weekday (Monday 25%,
Saturday 88%), nudged by the month: January is Dry January, December is office
parties. Then the big nights take over:

| night | peak | curve |
|---|---|---|
| Blackout Wednesday, St. Patrick's, New Year's Eve | 100% | St. Patrick's opens at 8 AM; NYE runs to 3 |
| SantaCon (second Saturday of December) | 95% | all-day party |
| Halloween (and the Saturday before it) | 92% / 90% | a big night out |
| Super Bowl Sunday | 92% | built around kickoff |
| Fourth of July, Memorial and Labor Day Sundays | 84–88% | |
| Mardi Gras, Cinco de Mayo, the Derby, March Madness | 75–85% | |
| Christmas Eve | 50% | |
| Thanksgiving, Easter, Christmas Day | 22–30% | opens at 4 for the regulars |

Rain and snow take 15% off an ordinary night's peak. Nobody skips
St. Patrick's because it is drizzling, so nothing at 90% or above is touched.

The number of people is the **square** of the level, not the level. The front
rows are what read as "packed", and on a straight line (or the 1.5 power,
which this shipped with first) a regular Friday at 80% already showed a wall of
heads to the bezel and looked identical to Blackout Wednesday. Squared, a
Friday leaves the front two rows thin and only the big nights close them.

People are dealt per night from the date: the same people sit in the same
places all night, and as the room fills they are joined, not replaced. Seats
fill first, then each standing row outward, shuffled within the row so a quiet
night is a few scattered regulars rather than the left end of the bar.

## Holidays

Two calendars, deliberately.

- **Dressing comes from Pixel Town.** `update_holiday()` and its two helpers are
  Pixel Town's, character for character, so the family agrees on when it is
  Halloween: October gets orange and purple pennants and pumpkins on the shelf,
  December gets lights along the top shelf, and so on. The test suite fails if
  they drift, when a Pixel Town checkout is next to this one.
- **The crowd comes from the bar's own calendar**, because Pixel Town has no
  Super Bowl, Mardi Gras, Derby, SantaCon or Blackout Wednesday. Those need real
  date arithmetic across month and year boundaries (Easter for Mardi Gras; the
  night of Dec 31 running into Jan 1), so days are counted from 1970 rather than
  derived from today's weekday.

A big night takes the pennants, the neon sign, the hats (green top hats on
St. Patrick's, party hats on NYE, Santa hats at SantaCon, witch hats at
Halloween, big hats at the Derby), jerseys with numbers on Super Bowl Sunday,
and beads at Mardi Gras. At midnight on New Year's Eve everyone raises a glass
and confetti comes down.

## What's on the TV

The TV follows the sports calendar, using the same date arithmetic as the
crowd. The big one-day events come first:

| | when | on the TV |
|---|---|---|
| Super Bowl | 2nd Sunday of February, from 10 AM | football |
| Daytona 500 | the Sunday after the Super Bowl, 2–6 PM | stock cars |
| March Madness | 3rd Thursday of March, then the days games are played through the title game | college hoops |
| The Masters | 2nd Sunday of April, 2–7 PM | golf, with the leader's score |
| Kentucky Derby | 1st Saturday of May, noon–7:30 PM | horses |
| Indy 500 | the Sunday before Memorial Day, 11 AM–5 PM | IndyCar |
| World Cup | the tournament dates, noon–10 PM | soccer |

After those come the leagues:

- **NFL:** Sundays from 1 PM, plus Monday and Thursday nights, from the Thursday after Labor Day to the Super Bowl, including January playoff Saturdays.
- **College football:** Saturdays from noon, late August to mid-December.
- **Football holidays:** Thanksgiving afternoon and the bowl games from Dec 20 to Jan 1.
- **Soccer:** European soccer on weekend mornings, and the Champions League on Tuesday and Wednesday afternoons.
- **October:** the baseball playoffs.
- **Other nights:** whatever's in season among baseball, the NBA and the NHL. The choice is made per night, so winter weeknights alternate between hockey and basketball.
- **Christmas:** a yule log on Christmas Eve, and the NBA on Christmas afternoon.
- **New Year's Eve:** the ball drop.

Most sports carry a score bug along the bottom of the TV: the two teams'
colours and scores plus the quarter, inning, period, half or match clock. A
game runs every three hours, so the score climbs through the evening and
resets for the late game. The races show the lap count instead.

World Cup dates are kept in a table, `WORLD_CUPS[]`, because FIFA fixes them
only a few years ahead. It holds 2026 (men's) and 2027 (women's). Add each
tournament once its dates are announced.

The **Holiday decorations** toggle turns off the dressing and the hats. The
crowd still follows the calendar, because that is the face's whole idea.

## Layout notes

- **The sign picks its own lettering:** the full name at 2x, the short name at
  2x, then the full name at 1x, decided from `text_width()` on each platform.
  BLACKOUT WED fits at 2x on emery; gabbro and basalt get BLACKOUT.
- **The TV is the biggest thing on the wall.** The sign is about two-thirds
  the width, and the TV fills the rest, down to just above the clean glasses on
  the top shelf. It measures 87x28 on gabbro, 83x29 on emery and 60x23 on
  basalt, which is enough room for a picture plus a score bug.
- **Decoration never goes on the sign.** Pennants hang in the strip between the
  clock's baseline and the sign; lights and motifs go on the top shelf. Same
  rule as Pixel Town's sign band.
- **The sign never dims.** When the bar is shut the room is drawn one palette
  level down, except the red CLOSED sign.
- **The bottom row replaces Pixel Town's sun times** in the same place and font:
  a pint glass filled to the current level and the percentage on the left, and
  on the right tonight's peak, the opening time when shut, or *last call*.
  Peak and opening time are computed from the same curves as the scene, so the
  row cannot promise a peak the room does not show.
- **No animation timer.** Like the rest of the family it redraws on the minute
  tick. The bartender moves, a different handful of people raise a glass, and
  the packed rows bob, once a minute.

## Verifying changes

    python3 tests/test_crowd_logic.py     # exits non-zero on failure
    python3 tools/preview.py              # shots/<platform>/<scene>.png + shots/sheet.png
    python3 tools/preview.py --list       # the scenes

The tests lift the whole drinking-calendar section and `crowd_count()` out of
`main.c` (never retyped), compile them with the host gcc under ASan/UBSan, and
check: the day count and weekdays; Easter; every big night's date in 2025–2027,
including Labor Day's Sunday falling in August in 2025 and Halloween on a
Saturday; opening and closing edges; the night belonging to the day it started;
weather; peaks; every minute of two years in four weathers; and that
`crowd_count()` never exceeds the room. They have been mutation-tested: moving
the 6 AM rollover, putting SantaCon on the first Saturday, moving Labor night
to the Monday and letting rain thin St. Patrick's are each caught.

`tools/preview.py` exists because the emulator could not be used: in this
build environment its firmware never answered pypkjs's first handshake, and
even where it runs, `emu-set-time` no-ops, so the big nights cannot be reached
by waiting for them. It compiles the real `main.c` against
`tools/preview_stub/pebble.h` with `time()` pinned to the scene. The scene is
exact; the status plate, clock and bottom row are system fonts the host does
not have and are lettered in DejaVu, so judge layout from these, not
typography. It is how the crowd-count overflow was caught before it shipped:
the first version filled ten times the slots that exist.

## Icons

    python3 tools/make_menu_icon.py

A beer mug, 25x25, opaque black on transparent, following Pixel Town's rules
for a `menuIcon` mask. The store icons were built from it with the shared
`tools/make_icons.py`'s `build()`; pixel-bar is not yet in that script's
`PROJECTS` list.
