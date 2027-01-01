#pragma once
#include "StudioCore/HierarchyPresentation.h"
#include "StudioLook.h"

// Small, consistent vector metaphors, not hardware button pictures. The
// hierarchy remains labelled so colour and symbols are never the only cues.
inline void drawHierarchyGlyph(juce::Graphics& g,sy85::studio::presentation::Tier tier,
                               juce::Rectangle<float> area,juce::Colour colour){
 using Tier=sy85::studio::presentation::Tier;
 const float scale=std::min(area.getWidth(),area.getHeight())/24.f;
 if(scale<=0)return;
 auto box=juce::Rectangle<float>(24*scale,24*scale).withCentre(area.getCentre());
 auto x=[&](float v){return box.getX()+v*scale;};
 auto y=[&](float v){return box.getY()+v*scale;};
 auto rect=[&](float a,float b,float w,float h){return juce::Rectangle<float>(x(a),y(b),w*scale,h*scale);};
 auto line=[&](float a,float b,float c,float d){g.drawLine(x(a),y(b),x(c),y(d),1.6f*scale);};
 auto outline=[&](float a,float b,float w,float h){g.drawRoundedRectangle(rect(a,b,w,h),1.4f*scale,1.5f*scale);};
 g.setColour(colour);
 switch(tier){
 case Tier::arrangement: // sequencer lanes
  for(int i=0;i<3;++i){outline(3,4+6*i,18,4);g.fillRoundedRectangle(rect(5+3*i,5+6*i,7,2),scale);}
  break;
 case Tier::track: // mixer channel strip
  outline(6,2,12,20);line(12,5,12,19);g.fillRoundedRectangle(rect(8.5f,10,7,4),scale);
  break;
 case Tier::instrument: // layered instrument/keyboard
  outline(3,7,18,13);outline(6,3,12,2);for(int i=1;i<4;++i)line(3+4.5f*i,13,3+4.5f*i,20);
  for(int i=0;i<3;++i)g.fillRect(rect(6+4.5f*i,8,2,6));
  break;
 case Tier::layer: // three overlapping planes
  for(int i=0;i<3;++i){
   juce::Path p;p.startNewSubPath(x(3),y(7+5*i));p.lineTo(x(12),y(3+5*i));
   p.lineTo(x(21),y(7+5*i));p.lineTo(x(12),y(11+5*i));p.closeSubPath();
   if(i==0)g.strokePath(p,juce::PathStrokeType(1.5f*scale));
   else{line(3,7+5*i,12,11+5*i);line(12,11+5*i,21,7+5*i);}
  }
  break;
 case Tier::sound: // oscillator with output
  g.drawEllipse(rect(2,3,18,18),1.5f*scale);
  {juce::Path p;p.startNewSubPath(x(5),y(12));p.cubicTo(x(7),y(4),x(10),y(4),x(11),y(12));p.cubicTo(x(13),y(20),x(16),y(20),x(18),y(12));g.strokePath(p,juce::PathStrokeType(1.5f*scale));}
  line(20,12,24,12);break;
 case Tier::waveform: // continuous waveform
  {juce::Path p;p.startNewSubPath(x(1),y(12));p.lineTo(x(4),y(12));p.lineTo(x(7),y(3));p.lineTo(x(11),y(20));p.lineTo(x(15),y(6));p.lineTo(x(18),y(15));p.lineTo(x(21),y(12));p.lineTo(x(23),y(12));g.strokePath(p,juce::PathStrokeType(1.6f*scale));}
  break;
 case Tier::sample: // discrete amplitudes
  line(2,12,22,12);
  for(int i=0;i<5;++i){const float v[]={8,4,17,7,14};line(4+4*i,12,4+4*i,v[i]);g.fillEllipse(rect(3+4*i,v[i]-1,2,2));}
  break;
 default:break;
 }
}
