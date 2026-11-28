#pragma once
#include <RE/A/Actor.h>
#include <RE/A/ActorValueInfo.h>

namespace Shield {
using Commit = void (*)(RE::Actor*, RE::ACTOR_VALUE_MODIFIER, RE::ActorValueInfo*, float, RE::Actor*);
bool Install();
void ResetStarvation();
}
