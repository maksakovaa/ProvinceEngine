#pragma once

#include "RelationshipOperationResult.h"

struct RelationshipValueResult
{
    RelationshipOperationResult result = RelationshipOperationResult::InvalidArgument;
    int value = 0;
};
