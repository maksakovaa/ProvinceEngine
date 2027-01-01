# Scenario dialogue runtime

# Scenario text: narration and dialogue

Scenario text is represented by `ScenarioTextLine` values inside a
`ShowTextSequenceInstruction`.

Each line has an explicit kind:
- `Narration`: descriptive text without a speaker.
- `Dialogue`: a character's line with a required speaker name.

Example:

```cpp
ScenarioTask greeting(ScriptExecutionContext)
{
    co_yield ShowTextSequenceInstruction{
        {
            {ScenarioTextKind::Narration, {}, "The street is quiet."},
            {ScenarioTextKind::Dialogue, "Stranger", "Could you help me?"},
            {ScenarioTextKind::Narration, {}, "The stranger waits."}
        },
        "after_greeting"
    };
}
```

The runner stores a `ContinueWait` in `GameState`. It contains the complete
sequence, current line index, and continuation fragment. Each player
confirmation advances exactly one line. Intermediate confirmations do not
resume the scenario coroutine; the final confirmation advances to the
continuation fragment and exposes `ScenarioResumeInput` with reason
`PlayerContinue`.

The sequence and its current index are serialized in scenario section schema version 2. Loading a save restores
the exact line, speaker, and position. The legacy single-text `continue`
wait format remains readable and is interpreted as one narration line.

The presentation layer reads the active line through
`GameApplication::currentScenarioText()` and submits
`ContinueScenarioAction{instanceId}` when the player confirms. The SDL
prototype labels narration separately and displays the speaker for dialogue.
These presentation details are independent of gameplay execution.

