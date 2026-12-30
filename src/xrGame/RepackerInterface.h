#pragma once
#include "inventory_space.h"

class IRepackerInterface
{
public:
    virtual ~IRepackerInterface() = default;

    // Repack current object with other. Returns true if still contains valid amount of content, false otherwise.
    virtual bool Repack(CInventoryItem* Other) = 0;

    // Returns true if contains valid amount of content, false otherwise.
    virtual bool IsValid() const = 0;
};
