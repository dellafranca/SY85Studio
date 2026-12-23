#pragma once
#include <juce_core/juce_core.h>
#include "BridgeBundlePath.h"
#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <array>
#endif
namespace sy85 {
inline juce::File bridgeDirectory(){
 auto path=juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", {});
 auto base=path.isNotEmpty()?juce::File(path):juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
 return base.getChildFile("SY85Studio");
}
inline juce::File bridgeExecutable(){
#if JUCE_WINDOWS
 static const char moduleAnchor=0;
 HMODULE module=nullptr;
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
     reinterpret_cast<LPCWSTR>(&moduleAnchor),&module))return {};
 std::array<wchar_t,32768> path{};
 const auto n=GetModuleFileNameW(module,path.data(),static_cast<DWORD>(path.size()));
 if(n==0||n>=path.size())return {};
 auto helper=bundledBridgePath(std::filesystem::path(path.data()));
 if(!helper.empty())return juce::File(juce::String(helper.c_str()));
#endif
 return {};
}
}
