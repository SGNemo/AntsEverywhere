// Export-Makro für Unreal: Dort ist SimCore ein eigenes Modul (AntSimCore, eigene DLL im Editor-Build).
// Unreal setzt ANTSIMCORE_API (dllexport im Modul, dllimport in Nutzern, leer im Monolith-Build).
// Außerhalb von Unreal (CMake, Cloud) ist ANTSIM_API leer.
#pragma once
#if defined(ANTSIMCORE_API)
#define ANTSIM_API ANTSIMCORE_API
#else
#define ANTSIM_API
#endif
#if defined(_MSC_VER)
#pragma warning(disable : 4251) // std::-Member in exportierten Klassen: gleiche Laufzeit, unkritisch
#endif
