#pragma once
#include <string>
#include <string_view>
#include <array>
namespace sy85::patches {
struct Category {std::string_view prefix,label;};
inline constexpr Category categories[]={
 {"AP","Acoustic piano"},{"OR","Organ"},{"KY","Keyboard"},{"BR","Brass"},{"ST","Strings"},
 {"BA","Bass"},{"GT","Guitar"},{"WN","Wind"},{"FI","Folk instrument"},{"CH","Choir"},
 {"TP","Tuned percussion"},{"SP","Synth pad"},{"SC","Synth comp"},{"SL","Synth lead"},
 {"ME","Musical effect"},{"SE","Sound effect"},{"DR","Drums"},{"MI","Miscellaneous instrument"},
 {"AT","Aftertouch"},{"MW","Modulation wheel"},{"CO","Combination"}
};
// Prefixes described in the user-supplied SY85 Getting Started manual p.26.
// Categories describe instrument families, not subjective listening claims.
inline std::string category(std::string_view name){
 if(name.size()>=3&&name[2]==' ')for(auto c:categories)if(name.substr(0,2)==c.prefix)return std::string(c.label);
 return "Uncategorized";
}
inline std::string slot(unsigned n){
 if(n>=64)return "?";return std::string(1,char('A'+n/8))+std::to_string(n%8+1);
}
}
