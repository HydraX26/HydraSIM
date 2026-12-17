#pragma once
#include <array>
namespace hydra::desktop {
struct Scenario {const char* id;const char* app;const char* label;};
inline constexpr std::array<Scenario,13> suite{{
    {"PIN-001","HydraPLANT","Wire signal pins on the chart"},
    {"PLANT-001","HydraPLANT","Plant editing and document round-trip"},
    {"VIEW-001","HydraPLANT","Offline, online and compare views"},
    {"DEPLOY-001","HydraPLANT","Deployment and revision isolation"},
    {"RUNTIME-001","HydraPLANT","Runtime, trends and virtual PLC"},
    {"TEMPLATE-001","HydraPLANT","Project examples and chart templates"},
    {"DEV-001","HydraDEV","Create, compile and publish a component"},
    {"EDITOR-001","HydraDEV","Source editor and field completion"},
    {"ENUM-001","HydraDEV","Enum codes and compiler recovery"},
    {"TRACE-001","HydraTrace","Diagnostic filters, export and trend playback"},
    {"RUNNER-001","HydraPLANT","Testing menu selection, playback and stop"},
    {"PIN-RUNTIME-001","HydraPLANT","Deploy a plant wired through the visible chart"},
    {"ENGINE-001","HydraPLANT","Native engine, compiler and deployment checks"}
}};
inline constexpr unsigned nativeIndex=unsigned(suite.size()-1);
inline constexpr unsigned desktopScenarios=(1u<<nativeIndex)-1;
inline constexpr unsigned allScenarios=(1u<<suite.size())-1;
}
