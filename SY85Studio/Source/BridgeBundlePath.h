#pragma once
#include <filesystem>
namespace sy85 {
// Locate resources relative to the actual loaded module, never the host EXE,
// current working directory or a PATH entry.
inline std::filesystem::path bundledBridgePath(const std::filesystem::path& module){
 if(module.empty()||!module.is_absolute()||module.extension()!=".vst3")return {};
 const auto arch=module.parent_path(),contents=arch.parent_path(),bundle=contents.parent_path();
 if(contents.filename()!="Contents"||bundle.extension()!=".vst3"||
    (arch.filename()!="x86_64-win"&&arch.filename()!="x86-win"&&arch.filename()!="arm64-win"))return {};
 return contents/"Resources"/"SY85Bridge.exe";
}
}
