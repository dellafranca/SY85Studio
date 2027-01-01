#pragma once
namespace sy85::studio {
// Presentation policy only. The editor still validates every native command
// against the existing connection, edit-buffer and busy-state safeguards.
struct ToolsContext {
 bool graphVisible=false, hierarchyVisible=false, draftOrFileBusy=false,
      followsCurrent=false, currentRoot=false;
};
inline constexpr bool returnToGraph(const ToolsContext& c){
 return !c.graphVisible||!c.hierarchyVisible;
}
inline constexpr bool nativeTools(const ToolsContext& c){
 return !c.graphVisible||(!c.draftOrFileBusy&&c.followsCurrent&&c.currentRoot);
}
enum class GraphReadAction {none,read,confirmSong,followHardware};
inline constexpr GraphReadAction graphReadAction(const ToolsContext& c,bool rootSelected,bool canRead,bool canConfirm){
 if(!c.graphVisible||!c.hierarchyVisible||c.draftOrFileBusy)return GraphReadAction::none;
 if(!c.followsCurrent)return GraphReadAction::followHardware;
 if(!c.currentRoot||!rootSelected)return GraphReadAction::none;
 if(canConfirm)return GraphReadAction::confirmSong;
 return canRead?GraphReadAction::read:GraphReadAction::none;
}
}
