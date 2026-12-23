#pragma once
#include <array>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
namespace sy85::ui {
// Yamaha SY85 Feature Reference pp. 16-18: MIDI 60 = C3, 0 = C-2,
// pan +/-31, note shift in semitones, fine tune in -7..+7 hardware steps.
enum class MusicalValue {number,note,pan,semitones,fineSteps};
inline std::string trimUpper(std::string_view s){
 auto a=s.find_first_not_of(" \t\r\n");if(a==s.npos)return {};
 auto b=s.find_last_not_of(" \t\r\n");
 std::string out(s.substr(a,b-a+1));
 for(auto& c:out)if(c>='a'&&c<='z')c=char(c-'a'+'A');return out;
}
inline std::optional<int> integer(std::string_view s){
 if(s.empty())return {};
 if(s.front()=='+'){s.remove_prefix(1);if(s.empty()||s.front()=='-'||s.front()=='+')return {};}
 int v=0;auto r=std::from_chars(s.data(),s.data()+s.size(),v);
 if(r.ec!=std::errc{}||r.ptr!=s.data()+s.size())return {};
 return v;
}
inline std::string noteName(int n){
 static constexpr std::array<const char*,12> names={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
 if(n<0||n>127)return {};
 return std::string(names[n%12])+std::to_string(n/12-2);
}
inline std::optional<int> parseNote(std::string_view input){
 auto s=trimUpper(input);if(s.empty())return {};
 if(auto v=integer(s);v&&*v>=0&&*v<=127)return v;
 int pitch=0;
 switch(s.front()){case 'C':pitch=0;break;case 'D':pitch=2;break;case 'E':pitch=4;break;case 'F':pitch=5;break;case 'G':pitch=7;break;case 'A':pitch=9;break;case 'B':pitch=11;break;default:return {};}
 size_t i=1;
 if(i<s.size()&&(s[i]=='#'||s[i]=='B')){pitch+=s[i]=='#'?1:-1;++i;}
 auto octave=integer(std::string_view(s).substr(i));if(!octave||*octave< -3||*octave>9)return {};
 int result=(*octave+2)*12+pitch;if(result<0||result>127)return {};return result;
}
inline std::string signedNumber(int n){return (n>0?"+":"")+std::to_string(n);}
inline std::string formatValue(MusicalValue kind,int n){
 switch(kind){
 case MusicalValue::note:return noteName(n);
 case MusicalValue::pan:return n==0?"C":std::string(n<0?"L":"R")+std::to_string(std::abs(n));
 case MusicalValue::semitones:return signedNumber(n)+" st";
 case MusicalValue::fineSteps:return signedNumber(n); // Not exact cents. See manual.
 default:return std::to_string(n);
 }
}
inline std::optional<int> parseValue(MusicalValue kind,std::string_view input,int low,int high){
 auto s=trimUpper(input);std::optional<int> n;
 if(kind==MusicalValue::note)n=parseNote(s);
 else if(kind==MusicalValue::pan&&(s=="C"||s=="CENTER"||s=="CENTRE"))n=0;
 else if(kind==MusicalValue::pan&&!s.empty()&&(s.front()=='L'||s.front()=='R')){
  auto magnitude=integer(trimUpper(std::string_view(s).substr(1)));
  if(magnitude&&*magnitude>=0&&*magnitude<=31)n=s.front()=='L'?-*magnitude:*magnitude;
 }else{
  if(kind==MusicalValue::semitones&&s.size()>=2&&s.ends_with("ST"))s=trimUpper(std::string_view(s).substr(0,s.size()-2));
  n=integer(s);
 }
 if(n&&(*n<low||*n>high))return {};
 return n;
}
// Map endpoint to the inclusive MIDI note range (128 equally spaced centres).
inline int rangeNote(double x,double width,bool low=true){
 if(!(width>0)||!std::isfinite(x)||!std::isfinite(width))return 0;
 const double position=std::clamp(x/width,0.0,1.0)*128.0;
 return std::clamp(int(low?std::floor(position):std::ceil(position)-1.0),0,127);
}
inline int rangeEndpoint(int proposed,int other,bool low){return low?std::clamp(proposed,0,other):std::clamp(proposed,other,127);}
inline double noteBoundary(int note,double width){return double(std::clamp(note,0,128))*width/128.0;}
}
