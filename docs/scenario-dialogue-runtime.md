# Scenario dialogue runtime

A dialogue line is an explicit scenario instruction. It is not a choice set and
does not consume a gameplay choice.

A C++ fragment can suspend at a line:

```cpp
ScenarioTask greeting(ScriptExecutionContext)
{
    co_yield WaitForContinueInstruction{
        "A stranger approaches and begins speaking.",
        "after_greeting"
    };
}
```

The runner stores a `ContinueWait` in `GameState`, including the text and
continuation fragment. The presentation layer reads it through
`GameApplication::currentScenarioDialogue()` and submits
`ContinueScenarioAction{instanceId}` when the player confirms.

The action is validated against the instance's current wait state. The
application queues the continue signal; the normal scenario execution cycle
resolves it, advances to the continuation fragment, and exposes a
`ScenarioResumeInput` with reason `PlayerContinue` and an empty payload.

Dialogue wait state and pending resume input are serialized with scenario
state. Loading a save restores the same visible line and continuation point.
Coroutine frames are still transient and are never serialized.

The SDL prototype currently uses ENTER to continue. This input is presentation
behavior; the instruction, wait state, action, and resolver are independent
of SDL.
