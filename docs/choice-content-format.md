# Choice content JSON format

Choice content is data, not executable behavior. A document contains a schema
version and an ordered array of choice sets.

## Version 1

```json
{
  "schemaVersion": 1,
  "choiceSets": [
    {
      "id": "door",
      "options": [
        {
          "id": "open",
          "text": "Open the door",
          "enabled": true,
          "condition": {
            "type": "numeric",
            "id": "character/player/attributes/strength",
            "op": "ge",
            "value": 5
          }
        },
        {
          "id": "leave",
          "text": "Leave",
          "condition": {
            "type": "all",
            "conditions": [
              {
                "type": "flag",
                "id": "world/location/hall",
                "equals": true
              },
              {
                "type": "not",
                "condition": {
                  "type": "numeric",
                  "id": "time/minute_of_day",
                  "op": "lt",
                  "value": 10
                }
              }
            ]
          }
        }
      ]
    }
  ]
}
```

### Choice sets and options

- `schemaVersion` is currently exactly `1`.
- `choiceSets` is an array. Every set has a unique, non-empty `id` and a
  non-empty `options` array.
- Optional `prompt` contains narrative text displayed above the options.
- Every option has a unique, non-empty `id` within its set and non-empty
  display `text`.
- `enabled` is optional and defaults to `true`.
- `condition` is optional. Without it, dynamic availability is not restricted
  by a condition.

Unknown fields are rejected so spelling mistakes do not silently change
content behavior.

### Condition expressions

| Type | Fields | Meaning |
|---|---|---|
| `numeric` | `id`, `op`, `value` | Compare a numeric value |
| `flag` | `id`, `equals` | Compare a boolean value |
| `all` | `conditions` | Every child must be true |
| `any` | `conditions` | At least one child must be true |
| `not` | `condition` | Negate one child |

Numeric operators: `eq`, `ne`, `lt`, `le`, `gt`, `ge`.
Logical arrays must not be empty. The `not` expression has exactly one child.
Condition depth and total node count are bounded by the engine's
`ChoiceConditionLimits`.

The `id` field is an abstract value identifier interpreted by the configured
`IChoiceConditionValueProvider`; it is not a C++ expression. The default
GameContext-backed provider currently supports game time, current location,
character needs, condition, attributes, relationships, and sleeping state.
Unknown identifiers fail closed (the condition is unavailable).

### Loading and errors

`ChoiceSetJsonLoader::load` parses and validates the complete document before
registering anything. Registration is a batch operation: if any set conflicts
with an existing registry entry, none of the sets from the document are added.
The loader reports malformed JSON, schema/condition validation errors, and
registry conflicts separately, including a JSON-style error path where
applicable.
