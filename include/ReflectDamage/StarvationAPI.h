#pragma once
// Starvation bridge ABI v1, introduced by ReflectDamage 0.3.1. Windows x64 C ABI.
namespace ReflectDamageAPI {
inline constexpr unsigned starvationABIVersion=1;
inline constexpr auto starvationSymbol="RD_ApplyStarvationDamage";
using ApplyStarvationDamage=bool (*)(float healthPoints);
}
