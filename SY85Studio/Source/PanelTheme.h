#pragma once
#include <cstdint>
namespace sy85::ui::theme {
// Shared, portable palette: satin graphite, silver legend, warm lamps,
// pale green LCD. No vendor logos, panel photos or character ROM.
inline constexpr uint32_t chassisTop=0xff30363b,chassisBottom=0xff15191d;
inline constexpr uint32_t bg=0xff181e22,surface=0xff292f34,edge=0xff535d63;
inline constexpr uint32_t ink=0xfff3f4ed,muted=0xffc4cbcb,alternate=0xff22292d;
inline constexpr uint32_t accent=0xffffc37f,ready=0xffc3e2b0,greenPanel=0xff243a34;
inline constexpr uint32_t selected=0xff3d4942,selectionEdge=0xff91a697;
inline constexpr uint32_t keyWell=0xff111619,keyTop=0xff374046,keyBottom=0xff232b2f;
inline constexpr uint32_t modeTop=0xff39434a,modeBottom=0xff263137;
inline constexpr uint32_t actionTop=0xff435b52,actionBottom=0xff293a34;
inline constexpr uint32_t activeTop=0xff40564c,activeBottom=0xff2b3b36;
inline constexpr uint32_t lampOff=0xff121615,lampOn=0xffffca84;
inline constexpr uint32_t faderWell=0xff0e1417,capTop=0xffe0e5e3,capBottom=0xff58646a;
inline constexpr uint32_t capRim=0xffb9c5c7,scale=0xffaab5b8;
inline constexpr uint32_t lcdBezel=0xff111815,lcdTop=0xffd5e6b1,lcdBottom=0xffa6c38c;
inline constexpr uint32_t lcdInk=0xff263b2b,lcdGhost=0xff617e56,lcdEdge=0xff728f62;
inline constexpr uint32_t lcdGlint=0xffedf2ca,digitsBg=0xff101a18,digitsInk=0xffdcf0ce;
inline constexpr uint32_t commandTop=0xffe2b579,commandBottom=0xffb88b55,commandInk=0xff171b1d;
inline constexpr uint32_t tabSurface=0xff21292e,tabActive=0xff37453e,channelSelected=0xff343d39;
inline constexpr uint32_t silverTop=0xfff4f5ec,silverMid=0xffc9ceca,silverBottom=0xffa1a7a5;
}
