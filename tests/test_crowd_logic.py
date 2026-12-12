#!/usr/bin/env python3
"""Exercise Pixel Bar's calendar and crowd logic by compiling it natively.

    python3 tests/test_crowd_logic.py        # exits non-zero on failure

Same approach as Pixel Town's tests/test_time_logic.py, for the same reason:
the emulator only ever renders at the wall clock, so Blackout Wednesday,
St. Patrick's at 8 AM and the small hours of New Year's Day are never
exercised on a device. This lifts the real code out of src/c/main.c — the
whole "THE DRINKING CALENDAR" section, verbatim, plus the functions named in
WANT, brace-matched — never retyped, or the test would only check the
transcription. It compiles them with the host gcc and drives them over every
case that matters.

If a Pixel Town checkout sits next to this one, it also checks that
update_holiday() and its helpers are still Pixel Town's, character for
character: the decorations are supposed to agree across the family.
"""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "src", "c", "main.c")
TOWN_CANDIDATES = [
    os.path.join(HERE, "..", "..", "pixel_town", "src", "c", "main.c"),
    os.path.join(HERE, "..", "..", "Pixel_town", "src", "c", "main.c"),
    os.path.join(HERE, "..", "..", "lordkeynes", "pixel_town", "src", "c", "main.c"),
]

WANT = ["weather_category", "crowd_count"]
SHARED_WITH_TOWN = ["first_weekday_of_month", "last_weekday_of_month", "update_holiday"]


def extract(src, name):
    """Pull one function out of the source by brace matching."""
    m = re.search(r"^static [^\n]*\b%s\s*\(" % re.escape(name), src, re.M)
    if not m:
        raise SystemExit("could not find %s() in main.c" % name)
    i = src.index("{", m.start())
    depth, j = 0, i
    while j < len(src):
        if src[j] == "{":
            depth += 1
        elif src[j] == "}":
            depth -= 1
            if depth == 0:
                return src[m.start():j + 1]
        j += 1
    raise SystemExit("unbalanced braces in %s()" % name)


def section(src, start_title, end_title):
    a = src.index("// " + start_title)
    b = src.index("// " + end_title)
    # back up to the ===== rule that opens the next section
    b = src.rindex("// ====", 0, b)
    return src[a:b]


HARNESS = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

__WEATHER_ENUM__
static int s_crowd_n = 0;

__CALENDAR__

__FUNCS__

static int fails = 0, checks = 0;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { printf("  FAIL "); \
    printf(__VA_ARGS__); printf(" (line %d)\n", __LINE__); fails++; } } while (0)

static int32_t D(int y, int m, int d) { return days_from_civil(y, m, d); }
static BarState at(int y, int m, int d, int hh, int mm, WeatherCat w) {
    BarState b; bar_state(D(y, m, d), hh * 60 + mm, w, &b); return b;
}
static const BigNight *bn(int y, int m, int d) { return big_night_on(D(y, m, d)); }
static int peak_of(int y, int m, int d, WeatherCat w) { int l; night_peak_minute(D(y, m, d), w, &l); return l; }
static int peak_min(int y, int m, int d) { return night_peak_minute(D(y, m, d), WCAT_CLEAR, NULL); }
/* The show at a wall-clock minute, for a bar that's open (so the hours
   don't hide the schedule) on that night's own kind. */
static TvShow tv_at(int y, int m, int d, int hh, int mm) {
    BarState b; bar_state(D(y, m, d), hh * 60 + mm, WCAT_CLEAR, &b);
    return tv_show(b.night, b.hm, true, b.kind);
}

int main(void) {
    /* ---------------- the day count itself ---------------- */
    printf("days_from_civil / civil_from_days / weekday_of\n");
    CHECK(D(1970, 1, 1) == 0, "epoch is day 0");
    CHECK(weekday_of(D(1970, 1, 1)) == 4, "1970-01-01 was a Thursday");
    CHECK(weekday_of(D(2026, 12, 11)) == 5, "2026-12-11 is a Friday");
    CHECK(weekday_of(D(2000, 2, 29)) == 2, "2000-02-29 was a Tuesday");
    CHECK(weekday_of(D(1969, 12, 31)) == 3, "a negative day still gets a weekday");
    for (int32_t z = D(1990, 1, 1); z < D(2100, 1, 1); z++) {
        int y, m, d; civil_from_days(z, &y, &m, &d);
        if (D(y, m, d) != z) { CHECK(0, "round trip broke at day %d", (int)z); break; }
        if (weekday_of(z + 1) != (weekday_of(z) + 1) % 7) { CHECK(0, "weekday skips at %d", (int)z); break; }
    }

    /* ---------------- Easter (Mardi Gras hangs off it) ---------------- */
    printf("easter_sunday\n");
    static const int E[][3] = {{1943,4,25}, {2024,3,31}, {2025,4,20}, {2026,4,5}, {2027,3,28},
                               {2028,4,16}, {2038,4,25}, {2285,3,22}};
    for (unsigned i = 0; i < sizeof E / sizeof E[0]; i++)
        CHECK(easter_sunday(E[i][0]) == D(E[i][0], E[i][1], E[i][2]), "Easter %d", E[i][0]);

    /* ---------------- the big nights land on the right dates ---------------- */
    printf("big nights\n");
    struct { int y, m, d, kind, peak; const char *what; } N[] = {
        {2026, 2, 8,  NIGHT_SUPERBOWL, 92,  "Super Bowl LX"},
        {2027, 2, 14, NIGHT_SUPERBOWL, 92,  "Super Bowl LXI"},
        {2026, 2, 17, NIGHT_MARDIGRAS, 85,  "Mardi Gras 2026"},
        {2027, 2, 9,  NIGHT_MARDIGRAS, 85,  "Mardi Gras 2027"},
        {2026, 3, 19, NIGHT_MADNESS,   75,  "first round Thursday 2026"},
        {2027, 3, 17, NIGHT_STPAT,     100, "St Pat's 2027 (a Wednesday)"},
        {2026, 5, 2,  NIGHT_DERBY,     80,  "Derby 2026"},
        {2026, 5, 5,  NIGHT_CINCO,     82,  "Cinco 2026"},
        {2026, 5, 24, NIGHT_USA,       84,  "Sunday of Memorial weekend 2026"},
        {2026, 7, 4,  NIGHT_USA,       88,  "the Fourth"},
        {2026, 9, 6,  NIGHT_USA,       82,  "Sunday of Labor weekend 2026"},
        {2025, 8, 31, NIGHT_USA,       82,  "Labor Day 2025 is Sep 1, so its Sunday is in AUGUST"},
        {2026, 10, 31, NIGHT_HALLOWEEN, 92, "Halloween 2026 is a Saturday: one night, the higher peak"},
        {2027, 10, 30, NIGHT_HALLOWEEN, 90, "Halloween Saturday 2027"},
        {2027, 10, 31, NIGHT_HALLOWEEN, 92, "Halloween 2027 itself"},
        {2026, 11, 25, NIGHT_THANKS,   100, "Blackout Wednesday 2026"},
        {2027, 11, 24, NIGHT_THANKS,   100, "Blackout Wednesday 2027"},
        {2026, 11, 26, NIGHT_THANKS,   30,  "Thanksgiving 2026"},
        {2026, 12, 12, NIGHT_SANTACON, 95,  "SantaCon 2026"},
        {2027, 12, 11, NIGHT_SANTACON, 95,  "SantaCon 2027"},
        {2026, 12, 24, NIGHT_XMAS,     50,  "Christmas Eve"},
        {2026, 12, 25, NIGHT_XMAS,     22,  "Christmas Day"},
        {2026, 12, 31, NIGHT_NYE,      100, "New Year's Eve"},
    };
    for (unsigned i = 0; i < sizeof N / sizeof N[0]; i++) {
        const BigNight *b = bn(N[i].y, N[i].m, N[i].d);
        CHECK(b && b->kind == N[i].kind && b->peak == N[i].peak, "%s", N[i].what);
    }
    CHECK(bn(2026, 12, 11) == NULL, "an ordinary Friday is not a big night");
    CHECK(bn(2026, 11, 24) == NULL, "the Tuesday before Thanksgiving is not a big night");
    CHECK(bn(2026, 12, 5) == NULL, "the FIRST Saturday of December is not SantaCon");
    CHECK(bn(2026, 10, 24) == NULL, "Halloween on a Saturday has no separate weekend night");
    /* Year boundaries: looking up Jan 1 after Dec 31 must rebuild the table. */
    CHECK(bn(2026, 12, 31) && bn(2027, 1, 1) == NULL && bn(2026, 12, 31), "table rebuilds across years");

    /* ---------------- opening and closing ---------------- */
    printf("bar_state: hours\n");
    CHECK(!at(2026, 12, 15, 3, 0, WCAT_CLEAR).open, "shut at 3 AM");
    CHECK(!at(2026, 12, 15, 10, 59, WCAT_CLEAR).open, "shut at 10:59");
    CHECK(at(2026, 12, 15, 11, 0, WCAT_CLEAR).open, "open at 11:00");
    CHECK(at(2026, 12, 16, 1, 59, WCAT_CLEAR).open, "open at 1:59 AM (Tuesday night)");
    CHECK(!at(2026, 12, 16, 2, 0, WCAT_CLEAR).open, "shut at 2:00 AM");
    CHECK(at(2027, 3, 17, 8, 0, WCAT_CLEAR).open, "St Pat's opens at 8");
    CHECK(!at(2027, 3, 17, 7, 59, WCAT_CLEAR).open, "...and not before");
    CHECK(!at(2026, 12, 25, 12, 0, WCAT_CLEAR).open, "Christmas Day is shut at noon");
    CHECK(at(2026, 12, 25, 16, 0, WCAT_CLEAR).open, "...and open at 4 for the regulars");
    CHECK(opening_minute(D(2026, 12, 15)) == 11 * 60, "a normal day opens at 11");
    CHECK(opening_minute(D(2027, 3, 17)) == 8 * 60, "St Pat's opens at 8");
    CHECK(opening_minute(D(2026, 12, 25)) == 16 * 60, "Christmas opens at 4");

    printf("bar_state: the night belongs to the day it started\n");
    {
        BarState b = at(2027, 1, 1, 0, 30, WCAT_CLEAR);
        CHECK(b.kind == NIGHT_NYE && b.night == D(2026, 12, 31) && b.hm == 1470,
              "00:30 on Jan 1 is still New Year's Eve");
        CHECK(at(2027, 1, 1, 2, 30, WCAT_CLEAR).open, "NYE runs to 3 AM");
        CHECK(!at(2027, 1, 1, 3, 0, WCAT_CLEAR).open, "...and not past it");
        CHECK(at(2026, 11, 26, 1, 0, WCAT_CLEAR).level >= 70,
              "1 AM Thursday is still Blackout Wednesday, not quiet Thanksgiving");
        CHECK(at(2026, 11, 26, 20, 0, WCAT_CLEAR).level <= 30, "Thanksgiving night itself is quiet");
    }

    printf("bar_state: how busy\n");
    CHECK(at(2026, 11, 25, 22, 0, WCAT_CLEAR).level == 100, "Blackout Wednesday at 10 PM is full");
    CHECK(at(2026, 12, 31, 23, 30, WCAT_CLEAR).level == 100, "NYE at 11:30 is full");
    CHECK(at(2026, 12, 25, 22, 0, WCAT_CLEAR).level <= 25, "Christmas night is near empty");
    CHECK(peak_of(2026, 12, 12, WCAT_CLEAR) > peak_of(2026, 12, 15, WCAT_CLEAR),
          "a Saturday beats a Tuesday");
    CHECK(peak_of(2027, 1, 15, WCAT_CLEAR) < peak_of(2027, 2, 12, WCAT_CLEAR),
          "a Friday in Dry January is quieter than one in February");
    CHECK(peak_of(2026, 12, 16, WCAT_RAIN) < peak_of(2026, 12, 16, WCAT_CLEAR),
          "rain thins an ordinary night");
    CHECK(peak_of(2026, 12, 16, WCAT_SNOW) < peak_of(2026, 12, 16, WCAT_CLEAR),
          "so does snow");
    CHECK(peak_of(2027, 3, 17, WCAT_RAIN) == peak_of(2027, 3, 17, WCAT_CLEAR),
          "nobody skips St Pat's for drizzle");
    CHECK(peak_of(2026, 12, 11, WCAT_CLEAR) <= 90, "an ordinary night never reads as a big one");
    CHECK(peak_min(2026, 12, 15) == 23 * 60, "an ordinary night peaks at 11");
    CHECK(peak_min(2027, 2, 14) >= 18 * 60 + 30 && peak_min(2027, 2, 14) <= 20 * 60,
          "the Super Bowl peaks around kickoff to halftime");
    CHECK(peak_min(2027, 3, 17) >= 17 * 60 && peak_min(2027, 3, 17) <= 18 * 60,
          "St Pat's peaks at 5-6 PM");

    printf("bar_state: every minute of two years\n");
    {
        int bad = 0;
        for (int32_t z = D(2026, 1, 1); z < D(2028, 1, 1) && bad < 5; z++) {
            for (int m = 0; m < 1440; m++) {
                for (int w = WCAT_CLEAR; w <= WCAT_STORM; w += 3) {
                    BarState b; bar_state(z, m, (WeatherCat)w, &b);
                    bool ok = b.level >= 0 && b.level <= 100 && (b.open == (b.level > 0))
                              && b.hm >= 360 && b.hm < 1800;
                    if (!ok && bad++ < 5) printf("  FAIL day %d min %d: open %d level %d hm %d\n",
                                                 (int)z, m, b.open, b.level, b.hm);
                }
            }
        }
        fails += bad; checks++;
    }

    /* ---------------- how many people that is ---------------- */
    printf("crowd_count\n");
    s_crowd_n = 76;
    CHECK(crowd_count(0) == 0, "an empty room");
    CHECK(crowd_count(100) == 76, "a full room is every slot, and no more");
    int prev = 0;
    for (int l = 0; l <= 100; l++) {
        int n = crowd_count(l);
        if (n < prev || n > 76) { CHECK(0, "crowd_count(%d) = %d", l, n); break; }
        prev = n;
    }
    CHECK(crowd_count(80) <= 76 * 70 / 100, "a regular Friday leaves the front rows thin");

    /* ---------------- what's on the TV ---------------- */
    printf("tv_show\n");
    struct { int y, m, d, hh, mm; TvShow want, or_else; const char *what; } T[] = {
        {2026, 2, 8, 18, 30,  TV_FOOTBALL, TV_FOOTBALL,      "Super Bowl LX"},
        {2027, 2, 14, 11, 0,  TV_FOOTBALL, TV_FOOTBALL,      "Super Bowl LXI, the pregame"},
        {2026, 2, 15, 15, 0,  TV_STOCK_CARS, TV_STOCK_CARS,    "Daytona 500 2026, the Sunday after"},
        {2027, 2, 21, 14, 0,  TV_STOCK_CARS, TV_STOCK_CARS,    "Daytona 500 2027"},
        {2026, 4, 12, 17, 0,  TV_GOLF, TV_GOLF,          "the Masters 2026, final round"},
        {2027, 4, 11, 16, 0,  TV_GOLF, TV_GOLF,          "the Masters 2027, final round"},
        {2026, 5, 24, 13, 0,  TV_INDYCAR, TV_INDYCAR,       "Indy 500 2026"},
        {2027, 5, 30, 12, 30, TV_INDYCAR, TV_INDYCAR,       "Indy 500 2027"},
        {2026, 5, 2, 18, 50,  TV_HORSES, TV_HORSES,        "Derby post time 2026"},
        {2027, 5, 1, 18, 50,  TV_HORSES, TV_HORSES,        "Derby post time 2027"},
        {2026, 6, 11, 15, 0,  TV_SOCCER, TV_SOCCER,        "World Cup 2026 opener"},
        {2026, 7, 19, 15, 0,  TV_SOCCER, TV_SOCCER,        "World Cup 2026 final"},
        {2026, 7, 20, 15, 0,  TV_BASEBALL, TV_BASEBALL,      "the day after the final, it's baseball"},
        {2027, 7, 1, 15, 0,   TV_SOCCER, TV_SOCCER,        "Women's World Cup 2027"},
        {2026, 3, 19, 14, 0,  TV_COLLEGE_HOOPS, TV_COLLEGE_HOOPS, "Madness, first Thursday"},
        {2026, 3, 27, 21, 0,  TV_COLLEGE_HOOPS, TV_COLLEGE_HOOPS, "Sweet 16 Friday"},
        {2026, 4, 6, 21, 0,   TV_COLLEGE_HOOPS, TV_COLLEGE_HOOPS, "the title game"},
        {2026, 3, 24, 21, 0,  TV_BASKETBALL, TV_HOCKEY,    "a dark Tuesday in the tournament (NBA or NHL night)"},
        {2026, 8, 5, 20, 0,   TV_BASEBALL, TV_BASEBALL,      "August is baseball"},
        {2026, 10, 12, 20, 30, TV_FOOTBALL, TV_FOOTBALL,     "Monday Night Football"},
        {2026, 10, 12, 19, 0, TV_BASEBALL, TV_BASEBALL,      "...but before kickoff, the playoffs"},
        {2026, 10, 15, 21, 0, TV_FOOTBALL, TV_FOOTBALL,      "Thursday Night Football"},
        {2026, 10, 18, 14, 0, TV_FOOTBALL, TV_FOOTBALL,      "NFL Sunday"},
        {2026, 10, 18, 11, 30, TV_SOCCER, TV_SOCCER,       "Sunday morning, the Premier League"},
        {2026, 10, 17, 15, 0, TV_FOOTBALL, TV_FOOTBALL,      "college Saturday"},
        {2026, 9, 9, 20, 0,   TV_BASEBALL, TV_BASEBALL,      "the Wednesday before kickoff"},
        {2026, 9, 10, 20, 30, TV_FOOTBALL, TV_FOOTBALL,      "NFL kickoff Thursday 2026"},
        {2026, 11, 26, 16, 0, TV_FOOTBALL, TV_FOOTBALL,      "Thanksgiving"},
        {2026, 12, 28, 20, 0, TV_FOOTBALL, TV_FOOTBALL,      "bowl season"},
        {2027, 1, 1, 17, 0,   TV_FOOTBALL, TV_FOOTBALL,      "New Year's Day bowls"},
        {2027, 1, 16, 17, 0,  TV_FOOTBALL, TV_FOOTBALL,      "playoff Saturday"},
        {2026, 12, 24, 20, 0, TV_YULE_LOG, TV_YULE_LOG,      "Christmas Eve"},
        {2026, 12, 25, 18, 0, TV_BASKETBALL, TV_BASKETBALL,    "Christmas Day is the NBA"},
        {2026, 12, 31, 23, 30, TV_BALL_DROP, TV_BALL_DROP,    "New Year's Eve"},
        {2027, 1, 1, 0, 30,   TV_BALL_DROP, TV_BALL_DROP,     "...and past midnight"},
        {2026, 3, 10, 20, 0,  TV_BASKETBALL, TV_HOCKEY,    "a March Tuesday"},
        {2026, 12, 26, 1, 0,  TV_BASKETBALL, TV_HOCKEY,    "1 AM after Christmas night is Dec 26: no more yule log"},
        {2027, 1, 25, 20, 30, TV_BASKETBALL, TV_HOCKEY,    "a Monday after the regular season: no MNF"},
    };
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) {
        TvShow got = tv_at(T[i].y, T[i].m, T[i].d, T[i].hh, T[i].mm);
        CHECK(got == T[i].want || got == T[i].or_else, "%s: got %d, want %d", T[i].what, got, T[i].want);
    }
    CHECK(tv_show(D(2026, 12, 11), 9 * 60, false, NIGHT_PLAIN) == TV_OFF, "a shut bar's TV is off");
    {   /* every winter weeknight is hockey or the NBA, and both turn up */
        int hockey = 0, hoops = 0, other = 0;
        for (int32_t z = D(2027, 1, 19); z <= D(2027, 3, 10); z++) {
            int wd = weekday_of(z);
            if (wd == 0 || wd == 6 || wd == 1 || wd == 4) continue;
            TvShow s = tv_show(z, 20 * 60 + 30, true, NIGHT_PLAIN);
            if (s == TV_HOCKEY) hockey++; else if (s == TV_BASKETBALL) hoops++; else other++;
        }
        CHECK(hockey >= 5 && hoops >= 5 && other == 0, "winter weeknights: %d hockey, %d NBA, %d other", hockey, hoops, other);
    }
    {   /* every minute of two years has something sensible on */
        int bad = 0;
        for (int32_t z = D(2026, 1, 1); z < D(2028, 1, 1); z++) {
            for (int m = 0; m < 1440; m += 5) {
                BarState b; bar_state(z, m, WCAT_CLEAR, &b);
                TvShow s = tv_show(b.night, b.hm, b.open, b.kind);
                if ((s == TV_OFF) != !b.open || s < TV_OFF || s > TV_BALL_DROP) bad++;
            }
        }
        CHECK(bad == 0, "%d minutes with the TV in the wrong state", bad);
    }

    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
"""


def main():
    src = open(SRC).read()
    weather = re.search(r"typedef enum \{[^}]*\} WeatherCat;", src).group(0)
    calendar = section(src, "THE DRINKING CALENDAR", "THE CROWD")
    funcs = "\n\n".join(extract(src, n) for n in WANT)
    code = (HARNESS.replace("__WEATHER_ENUM__", weather)
            .replace("__CALENDAR__", calendar)
            .replace("__FUNCS__", funcs))

    failed = False
    with tempfile.TemporaryDirectory() as tmp:
        c = os.path.join(tmp, "t.c")
        exe = os.path.join(tmp, "t")
        open(c, "w").write(code)
        subprocess.check_call(["gcc", "-O1", "-Wall", "-Wno-unused-function",
                               "-fsanitize=address,undefined", "-o", exe, c])
        failed = subprocess.call([exe]) != 0

    town = next((p for p in TOWN_CANDIDATES if os.path.exists(p)), None)
    if town:
        print("Pixel Town's calendar (%s)" % os.path.relpath(town))
        tsrc = open(town).read()
        for name in SHARED_WITH_TOWN:
            if extract(src, name) != extract(tsrc, name):
                print("  FAIL %s() has drifted from Pixel Town's" % name)
                failed = True
    else:
        print("(no Pixel Town checkout alongside; skipped the shared-calendar check)")

    print("FAILED" if failed else "ok")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
