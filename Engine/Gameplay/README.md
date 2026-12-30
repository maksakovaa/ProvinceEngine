# Gameplay foundation

`GameContext` exposes a small set of gameplay contracts. It does not expose
`GameState` directly and does not own the services.

Current contracts:

- `IWorld` — reading and changing the current location identifier.
- `ITimeSystem` — reading game time and advancing it in whole minutes.

`WorldService` and `TimeSystem` are the first concrete implementations. They
operate on their corresponding parts of `GameState`; the state remains the
source of persistent data.

The location setter currently validates only that the identifier is non-empty.
Checking that a location exists belongs to a future location registry/navigation
system, which has not been introduced yet.

`GameApplication` is currently the composition root: it owns `GameState`,
creates services over its sub-states, and then constructs `GameContext` from
the service interfaces. Other gameplay code should depend on the interfaces,
not on these concrete service classes.
