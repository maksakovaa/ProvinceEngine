# Province legacy status inventory

## Sources and scope

The QSP source is `zz_funcs` → `set_statuses` in the exported `game.txt`.
The legacy Qt implementation is `StatusController`. The available refactor
patch confirms that it reads `GameState`, a read-only status-sex-query
interface, `ClothController`, and `status_strings.json`; dedicated routines
include `collectNude` and `collectRubbing`.

This document is an inventory, not an implementation. The existing
`CharacterStatusProvider` only knows the five metrics currently represented
in `CharacterData`. Most QSP variables have no equivalent in that model yet.

## QSP display order

`set_statuses` starts at position 1 and assigns each `ind_*` key sequentially.
The old numeric comments are not the actual array positions.

| Position | Key | Icon key(s) | Domain |
|---:|---|---|---|
| 1 | `makeup` | `makeup<<makeup>>` | appearance |
| 2 | `dress` | `dress_*`, `dirty` | clothing |
| 3 | `nude` | `nude`, `all_nude`, `towel` | clothing/appearance |
| 4 | `dampness` | `wet_pantN`, `wet_vaginN` | derived condition |
| 5 | `rub` | `broken_heart` | derived condition; two read-only queries |
| 6 | `pain` | `pain` | derived condition |
| 7 | `wday` | `wday0`, `wday1` | cycle state |
| 8 | `sweat` | `sweatN` | derived condition |
| 9 | `PillsAndCondoms` | `pills`, `condoms` | gameplay state |
| 10 | `mouthsmell` | `mouthsmell` | temporary derived state |
| 11 | `cum` | `cum` | temporary derived state |
| 12 | `sperma` | `sperma` | temporary derived state |
| 13 | `depilation` | `depilation` | appearance |
| 14 | `toy` | `toy` | gameplay state |
| 15 | `pin` | `pin` | derived condition |
| 16 | `ass` | `ass` | derived condition |
| 17 | `remedy` | `remedy` | illness/mood |
| 18 | `books` | `books0`…`books3` | need/desire |
| 19 | `drunk` | `drunk` | intoxication |
| 20 | `frost` | `frost` | temperature condition |
| 21 | `addict` | `addict` | substance-effect state |
| 22 | `basket_full` | `basket_full`, `basket` | inventory reminder |
| 23 | `debt` | `debt` | financial reminder |
| 24 | `work` | `work` | work schedule |
| 25 | `info` | `info` | quest/task reminder |
| 26 | `vagina_issues` | `vagina_issues` | disease state |
| 27 | `rose` | `rose` | meeting reminder |
| 28 | `hangover` | `hangover` | after-effect |
| 29 | `closed_door` | `closed_door` | schedule/promise |
| 30 | `tryst_house` | `tryst_house` | meeting reminder |
| 31 | `christmas` | `christmas` | calendar event |
| 32 | `no_alcohol` | `no_alcohol` | gameplay commitment |
| 33 | `gel_rubbing` | `gel_rubbing` | active-use reminder |
| 34 | `pregnancy` | `pregnancy` | pregnancy state |
| 35 | `bell` | `bell` | vacation reminder |
| 36 | `bugs` | `bugs` | debug-only |

The QSP renderer emits non-empty entries in array order. The first eleven
visible entries go to the primary strip; remaining entries go to a secondary
strip.

## Conditions explicitly present in QSP

- `rub`: active when either rubbing query is non-zero; its tooltip combines
  separate localized fragments for each active area.
- `pain`: composed from two legacy pain counters.
- `pin`: composed from several independent pain counters.
- `ass`: depends on the legacy spanking counter.
- `depilation`: shown for positive `leghair`.
- `sweat`: shown for positive `sweat`, with level-specific text.
- `dress`: clothing description supplies the tooltip; clothing category
  selects the icon; dirty clothing overrides icon and text.
- `wday`: shown during menstruation when pregnancy is absent; protection flag
  selects icon and tooltip.
- `pregnancy`: shown for known pregnancy before the delivery boundary, with a
  separate state at the boundary.
- `mouthsmell`: shown for positive `cumlip`.
- `cum` / `sperma`: combine independent temporary state flags.
- `dampness` / `nude`: depend on clothing slots and a dampness query; icon
  and text vary by clothing state.
- `toy`: combines two active-use flags.
- `remedy`: combines illness-stage ranges and mood/depression ranges.
- `books`: shown for positive `nerdism`; a clamped level selects icon/text.
- `drunk`: shown for positive `alko`; three severity bands.
- `frost`: shown for positive `frost`; three severity bands.
- `addict`: shown for positive drug status; text depends on status bands and
  the effect flag.
- `basket_full`: shown when basket contents exist; icon changes at capacity.
- `debt`: shown for positive `house_debt`.
- `work`: aggregates job/day/hour predicates; one overdue branch updates the
  legacy missed-shift counter.
- `info`: aggregates office assignment and quest-stage reminders.
- `vagina_estrus`: the display condition exists, but its `ind_vagina_estrus`
  position assignment is commented out in this `set_statuses` implementation.
  Treat this as an unresolved legacy inconsistency, not as a valid ordered slot.
- `vagina_issues`: composed from several disease counters.
- `rose`: shown for an active date; text changes before/at meeting hour.
- `PillsAndCondoms`: shown when either related flag is active; icon and text
  distinguish the active combination.
- `hangover`: depends on alcohol and hangover-day state.
- `closed_door`: depends on a day/hour window and quest flags.
- `tryst_house`: depends on current day and a bounded NPC quest-stage range.
- `christmas`: depends on date, age, school state, and hour.
- `no_alcohol`: depends on alcoholism and an abstinence-day marker.
- `bad_sex`: shown for a positive corresponding counter.
- `gel_rubbing`: shown for a positive corresponding use counter.
- `bell`: shown during vacation; tooltip uses current holiday text.
- `bugs`: debug-only diagnostics, not a normal player-facing status.

## ProvinceEngine architecture mapping

Separate four concerns:

1. **Derived character statuses**: facts derived from character state, such as
   appearance, clothing, condition, illness, or cycle state. These can be
   exposed by focused providers.
2. **Gameplay reminders**: work, meetings, tasks, calendar events, debt, and
   inventory reminders. These belong to their owning gameplay subsystem, not
   the character metric provider.
3. **Temporary effects**: retain `CharacterEffect` only when the gameplay model
   explicitly represents an active effect with duration/stacks.
4. **Presentation metadata**: icon keys, localized tooltip/title, order, and
   visibility belong to content/presentation configuration.

Do not port the legacy `StatusController` wholesale. Reuse its separation of
read-only state queries and presentation collection. Do not invent missing
fields, thresholds, or state ownership. Map each source variable to an existing
ProvinceEngine API first; identify missing gameplay models separately. Keep
localized strings out of gameplay rules. Treat `bugs` as a development
diagnostic.


## Clothing branch details

The inspected `set_statuses` implementation uses `cloth[0]` for the main
outfit category and `cloth[1]` for the underwear condition. The `dress`
indicator is omitted for naked/towel states; other outfit categories select
their corresponding icon, and dirty clothing overrides that icon and tooltip.
The `nude` indicator distinguishes fully nude, underwear-only, towel, and
selected no-underwear states. A swimsuit has no separate `nude` indicator.

The current `CharacterClothingStatusProvider` implements only branches that
can be represented by `CharacterClothingState`. It intentionally does not
recreate the skirt/modesty-specific tooltip because the legacy branch also
checks `shameless['flag']`, which has no typed equivalent yet. The dampness
indicator is also separate: it requires the legacy sexual-state dampness query
and is not inferred from clothing alone.
