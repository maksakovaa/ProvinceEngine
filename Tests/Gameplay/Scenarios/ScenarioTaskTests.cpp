#include "Engine/Gameplay/Scenarios/ScenarioTask.h"

#include <cstdlib>
#include <stdexcept>
#include <utility>

namespace
{
void require(bool condition)
{
    if (!condition)
        std::abort();
}

ScenarioTask makeInstructionTask()
{
    co_yield ContinueInstruction{"next"};
    co_yield WaitForEventInstruction{"signal", "after_signal"};
}

ScenarioTask makeCompletedTask()
{
    co_return;
}

ScenarioTask makeFailingTask()
{
    throw std::runtime_error("scenario failure");
    co_return;
}

int destroyedObjects = 0;

struct FrameLifetimeProbe
{
    ~FrameLifetimeProbe() { ++destroyedObjects; }
};

ScenarioTask makeTaskWithLocalLifetime()
{
    FrameLifetimeProbe probe;
    co_yield ContinueInstruction{"next"};
}

void testTaskStartsSuspendedAndYieldsInstructions()
{
    auto task = makeInstructionTask();
    require(task.valid());
    require(!task.done());
    require(task.currentInstruction() == nullptr);

    require(task.resume() == ScenarioTaskResumeStatus::Suspended);
    require(task.currentInstruction() != nullptr);
    require(std::holds_alternative<ContinueInstruction>(
        *task.currentInstruction()));
    require(std::get<ContinueInstruction>(*task.currentInstruction()).nextPointId
        == "next");

    require(task.resume() == ScenarioTaskResumeStatus::Suspended);
    require(std::holds_alternative<WaitForEventInstruction>(
        *task.currentInstruction()));

    require(task.resume() == ScenarioTaskResumeStatus::Completed);
    require(task.done());
    require(task.currentInstruction() == nullptr);
}

void testMoveTransfersCoroutineOwnership()
{
    auto original = makeInstructionTask();
    require(original.valid());

    auto moved = std::move(original);
    require(!original.valid());
    require(moved.valid());
    require(moved.resume() == ScenarioTaskResumeStatus::Suspended);
}

void testCompletedTaskAndInvalidTask()
{
    ScenarioTask empty;
    require(empty.resume() == ScenarioTaskResumeStatus::InvalidTask);

    auto completed = makeCompletedTask();
    require(completed.resume() == ScenarioTaskResumeStatus::Completed);
    require(completed.done());
    require(completed.resume() == ScenarioTaskResumeStatus::Completed);
}

void testExceptionsAreCaptured()
{
    auto task = makeFailingTask();
    require(task.resume() == ScenarioTaskResumeStatus::Failed);
    require(task.exception() != nullptr);
    require(task.done());
}

void testResetDestroysCoroutineFrame()
{
    destroyedObjects = 0;
    {
        auto task = makeTaskWithLocalLifetime();
        require(task.resume() == ScenarioTaskResumeStatus::Suspended);
        require(destroyedObjects == 0);
        task.reset();
        require(!task.valid());
        require(destroyedObjects == 1);
    }
    require(destroyedObjects == 1);
}

void testMoveAssignmentDestroysPreviousFrame()
{
    destroyedObjects = 0;
    auto first = makeTaskWithLocalLifetime();
    require(first.resume() == ScenarioTaskResumeStatus::Suspended);

    auto second = makeInstructionTask();
    first = std::move(second);
    require(destroyedObjects == 1);
    require(first.valid());
    require(!second.valid());
}
}

int main()
{
    testTaskStartsSuspendedAndYieldsInstructions();
    testMoveTransfersCoroutineOwnership();
    testCompletedTaskAndInvalidTask();
    testExceptionsAreCaptured();
    testResetDestroysCoroutineFrame();
    testMoveAssignmentDestroysPreviousFrame();
}
