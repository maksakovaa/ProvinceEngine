# Legacy Province statuses: state/API mapping audit

This audit compares the QSP `set_statuses` inventory with the current
ProvinceEngine branch. It identifies existing state, implemented read-only
status providers, and gameplay models that are still absent.

## Current state available in ProvinceEngine

The current persistent character model contains:

- `CharacterIdentity`: stable ID and display name.
- `CharacterNeeds`: food, water, energy.
- `CharacterCondition`: health and mood.
- `CharacterAttributes`: generic integer map, without a defined schema for
  legacy Province variables.
- `CharacterNeedsProgress`: hungry-time and no-sleep-time counters.
- `CharacterRestState`: sleeping flag.
- `CharacterEffect`: active effect IDs, optional remaining game minutes, stacks.
- `GameState::time`: day number and minute of day.
- `CharacterRelationshipsState`: per-NPC relationship metric maps.
- `IGameTime`: read-only day/minute access and an operation to advance time
  while processing a character.

There is a partial typed clothing model for the current outfit category,
underwear, stockings, dirtiness, and skirt metadata. Individual clothing slots
and complete coverage rules are not modeled. Other missing typed state includes
body/appearance details, menstrual/pregnancy state, illness counters, substance
use, inventory contents, employment schedules, calendar appointments, and
quest flags.

## Status-by-status mapping

| Legacy status | Existing state/API | Missing source or ownership | Recommended owner |
|---|---|---|---|
| `makeup` | none | makeup level and appearance state | character appearance |
| `dress` | `CharacterData::clothing` plus `CharacterClothingStatusProvider` | localized outfit description and sweat-dependent dirty tooltip variant | equipment/clothing + content |
| `nude` | `CharacterData::clothing` plus `CharacterClothingStatusProvider` | individual underwear slots and skirt/modesty coverage rules | equipment/clothing |
| `dampness` | none | dampness query and clothing-dependent variant | character condition/body state |
| `rub` | none | separate read-only condition queries and localized fragments | character condition/health |
| `pain` | `CharacterCondition.health` is not equivalent | distinct pain counters and source locations | character condition/health |
| `wday` | `GameState::time` only gives calendar position | cycle state and protection flag | reproductive/cycle gameplay model |
| `sweat` | none | sweat level | character condition |
| `PillsAndCondoms` | none | protection inventory/use flags | inventory + gameplay |
| `mouthsmell` | none | temporary condition flag | character condition |
| `cum`, `sperma` | none | separate temporary residue flags | character condition / cleanup mechanics |
| `depilation` | none | body appearance value | character appearance |
| `toy` | none | active-use flags | gameplay/body state |
| `pin`, `ass` | none | separate pain/spanking counters | character condition |
| `remedy` | `CharacterCondition.mood` is only a partial unrelated source | illness progression and mood/depression bands | health/mental condition |
| `books` | no direct field; generic attributes are not a defined substitute | reading desire/nerdism | needs or character progression |
| `drunk` | none | alcohol level/intoxication state | substance/condition system |
| `frost` | none | cold exposure level | character condition |
| `addict` | none | substance status/effect state | substance system |
| `basket_full` | none | basket inventory and capacity | inventory |
| `debt` | none | housing debt balance | economy |
| `work` | `GameState::time` supplies day/time only | job assignments, work windows, attendance state | employment |
| `info` | relationship metrics exist, but are not quest state | office assignments and quest-stage flags | quest/task system |
| `vagina_issues` | none | disease-specific counters | health/condition |
| `rose` | time exists, but no appointment state | date target, meeting hour, participant | calendar/relationship gameplay |
| `hangover` | `CharacterEffect` could represent a timed effect only if the gameplay rules define it that way | alcohol/hangover source state and legacy display rules | substance/condition system |
| `closed_door` | time and NPC relationship records exist | sister quest flags and promise state | quest/task system |
| `tryst_house` | time and NPC relationship records exist | date marker and bounded NPC quest stage | quest/task system |
| `christmas` | time exists | age, school completion/block state, event calendar | calendar/education gameplay |
| `no_alcohol` | none | alcoholism and abstinence-day marker | substance/commitment system |
| `gel_rubbing` | none | active-use counter | gameplay/condition system |
| `pregnancy` | none | pregnancy duration/knowledge and delivery state | reproductive gameplay model |
| `bell` | time exists | vacation state and localized holiday description | calendar/education gameplay |
| `bugs` | no gameplay state required | debug diagnostics only | developer diagnostics |

`vagina_estrus` has a condition in the QSP body, but its `ind_*` slot
assignment is commented out in the inspected source. It is not counted as an
active ordered status until that source inconsistency is resolved.

## Clothing model introduced

`CharacterData::clothing` now stores a typed `CharacterClothingState`:

- `outfitType`: stable gameplay category (none, towel, swimsuit, sundress,
  school uniform, waitress uniform, sportswear, jeans, skirt, casual, evening,
  office, revealing, blouse-and-shorts, other);
- `underwearWorn`;
- `stockingsWorn`;
- `dirty`;
- `skirtStyle`: explicit wardrobe metadata used by coverage rules.

This is deliberately not a wardrobe/inventory implementation. It stores only
the current facts needed to derive appearance indicators; it does not store
localized names, icon keys, prices, bonuses, clothing condition durability, or
SDL resources. `skirtStyle` is separate from `outfitType` because the legacy
`is_skirt` helper consulted wardrobe metadata rather than simply comparing
the displayed outfit category.

The characters serializer writes this object and accepts older payloads with
no `clothing` object by using the default empty outfit state. Unknown outfit
category strings and malformed clothing fields are rejected. The section schema
remains backward-compatible at version 1 because the new object is optional for
older saves.

## Important boundaries

### Do not overload generic attributes

`CharacterAttributes::values` is a generic numeric map, but it does not define
the meaning, units, valid range, persistence contract, or ownership of legacy
variables. It must not become an untyped dumping ground for clothing, disease,
quest, calendar, and temporary-condition data. Introduce typed state or
subsystem-owned query interfaces when a feature is actually ported.

### Do not infer statuses from the current five metrics

The existing `CharacterStatusProvider` can only evaluate health, mood, food,
water, and energy thresholds. The legacy status list is not a set of thresholds
over those five values. The provider should remain a small metric-based
component; it should not grow into a monolithic `set_statuses` clone.

### Keep state ownership separate from status composition

A future composition layer may gather status entries from several focused
providers, then apply stable legacy ordering and presentation metadata. It
should not own or mutate the source gameplay state. In particular, the QSP
`work` routine contains an overdue branch that mutates missed-shift state;
that side effect must be moved to employment/time gameplay processing, never
repeated as a side effect of rendering or collecting statuses.

## Recommended implementation sequence

1. Keep the current metric provider unchanged.
2. Define the first missing typed model only when its gameplay subsystem is
   selected for implementation. Clothing/appearance is a coherent first
   candidate because three adjacent legacy entries depend on the same source.
3. Give each source subsystem a read-only query/provider contract.
4. Add a presentation composition step that merges entries and applies the
   recorded legacy order.
5. Port localized text and icon variants through content/presentation metadata,
   not hard-coded strings in gameplay code.
6. Port reminder groups (work, appointments, tasks, calendar) from their owning
   systems after those systems exist.

No gameplay fields or interfaces are added by this audit.


## Clothing-derived status provider

`CharacterClothingStatusProvider` is a focused, read-only source for the
legacy `dress` and `nude` indicators. It does not change the metric-based
`CharacterStatusProvider` and does not own clothing state.

The provider reproduces the clothing-category branches that are expressible
with the current typed model:

- no outfit: fully nude or underwear-only;
- towel: towel indicator;
- swimsuit: outfit indicator, without a separate nude indicator;
- other outfits: outfit indicator, and a nude indicator when underwear is
  absent;
- dirty clothing overrides the regular outfit icon and tooltip.

Icon keys and localized tooltips are supplied through
`CharacterClothingStatusConfig`. Missing metadata suppresses the corresponding
status rather than inventing a label or resource. The legacy skirt/modesty
wording is not reproduced yet: the old condition also depended on a separate
modesty flag that is not represented in `CharacterData`. The current
`underwearWorn` flag is a simplified aggregate and does not distinguish
individual underwear slots. Stockings are retained in state but are not used
by these two legacy status branches.


The clothing provider currently produces `dress` and `nude` entries from the
typed clothing state. It is intentionally not a complete port of `set_statuses`:
individual clothing slots, the legacy modesty flag, and sweat-dependent dirty
tooltip variants are still absent. Presentation metadata is injected through
`CharacterClothingStatusConfig`; the provider contains no localized strings.
