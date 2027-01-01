#pragma once
#include "StudioLook.h"
#include "StudioCore/HierarchyPresentation.h"
#include "HierarchyGlyphs.h"

// Native keyboard-accessible TextButton with custom, non-condensed typography.
// No global look-and-feel changes to the existing hardware editor.
class HierarchyCard final:public juce::TextButton {
 juce::String title,detail,role;
 juce::Colour tint{0xffaab5ee};
 bool dormant=false,trackCompact=false,warning=false;
 sy85::studio::presentation::Tier kind=sy85::studio::presentation::Tier::instrument;
public:
 void setCard(sy85::studio::presentation::Tier tier,juce::String name,juce::String secondary,
              juce::String accessibleName,bool selected,bool enabled,bool off=false,bool isTrack=false,bool incomplete=false,juce::String partLabel={}){
  kind=tier;tint=juce::Colour(sy85::studio::presentation::style(tier).colour);
  title=std::move(name);detail=std::move(secondary);role=std::move(partLabel);dormant=off;trackCompact=isTrack;warning=incomplete;
  setButtonText(accessibleName);setTooltip(accessibleName);
  setToggleState(selected,juce::dontSendNotification);setEnabled(enabled);repaint();
 }
 void paintButton(juce::Graphics& g,bool hovered,bool pressed)override{
  auto r=getLocalBounds().toFloat().reduced(.5f);
  if(r.isEmpty())return;
  const bool selected=getToggleState(),clickable=isEnabled();
  const auto neutral=juce::Colour(0xff20282e);
  const float colourAmount=selected?.24f:dormant||!clickable?.035f:.105f;
  auto fill=neutral.interpolatedWith(tint,colourAmount);
  if(hovered&&clickable)fill=fill.brighter(.07f);
  if(pressed)fill=fill.darker(.09f);
  g.setColour(fill);g.fillRoundedRectangle(r,5.0f);
  g.setColour(selected?tint:tint.withAlpha(dormant||!clickable?.17f:.40f));
  g.drawRoundedRectangle(r.reduced(.6f),5.0f,selected?1.6f:.8f);
  if(selected){auto rail=r.reduced(2.0f,5.0f).removeFromLeft(3.0f);g.setColour(tint);g.fillRoundedRectangle(rail,1.5f);}
  if(hasKeyboardFocus(false)){g.setColour(juce::Colours::white.withAlpha(.85f));g.drawRoundedRectangle(r.reduced(2.2f),4.0f,1.0f);}
  auto text=getLocalBounds().reduced(trackCompact?3:9,3);
  const bool tall=getHeight()>=40;
  if(warning){
   auto badge=text.removeFromRight(12).removeFromTop(15);
   g.setColour(juce::Colour(0xffffcf83));g.setFont(juce::Font(juce::FontOptions(12.0f,juce::Font::bold)));
   g.drawText("!",badge,juce::Justification::centred,true);
  }
  if(kind!=sy85::studio::presentation::Tier::arrangement&&role.isEmpty()){const int wanted=trackCompact&&text.getHeight()>=65?65:44;if(text.getHeight()>wanted){text.removeFromTop((text.getHeight()-wanted)/2);text.setHeight(wanted);}}
  const auto headingColour=clickable&&!dormant?juce::Colour(0xfff1f4f5):juce::Colour(0xffb2bec5);
  g.setColour(headingColour);
  if(kind==sy85::studio::presentation::Tier::arrangement){
   auto name=text.removeFromLeft(text.getWidth()*48/100);
   g.setFont(juce::Font(juce::FontOptions(15.0f,juce::Font::bold)));
   g.drawFittedText(title,name,juce::Justification::centredLeft,1,.70f);
   g.setColour(tint);g.setFont(juce::Font(juce::FontOptions(12.0f)));
   g.drawFittedText(detail,text.reduced(3,0),juce::Justification::centredRight,1,.65f);
  }else if(role.isNotEmpty()){
   // A labelled sub-card in the combined Sound lane. Preserve its
   // identity even when the asset itself is missing.
   if(text.getHeight()>=48){
    if(text.getHeight()>58){text.removeFromTop((text.getHeight()-58)/2);text.setHeight(58);}
    g.setColour(tint);g.setFont(juce::Font(juce::FontOptions(11.5f,juce::Font::bold)));
    auto roleRow=text.removeFromTop(15);
    if(roleRow.getWidth()>65)drawHierarchyGlyph(g,kind,roleRow.removeFromLeft(20).toFloat().reduced(2,0),tint);
    g.drawFittedText(role,roleRow,juce::Justification::centredLeft,1,.62f);
    g.setColour(headingColour);g.setFont(juce::Font(juce::FontOptions(14.0f,juce::Font::bold)));
    g.drawFittedText(title,text.removeFromTop(19),juce::Justification::centredLeft,1,.7f);
    g.setColour(dormant?juce::Colour(0xffa8b3ba):tint);g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.drawText(detail,text,juce::Justification::centredLeft,true);
   }else if(text.getHeight()>=32){
    g.setColour(tint);g.setFont(juce::Font(juce::FontOptions(11.5f,juce::Font::bold)));
    auto roleRow=text.removeFromTop(15);
    if(roleRow.getWidth()>65)drawHierarchyGlyph(g,kind,roleRow.removeFromLeft(20).toFloat().reduced(2,0),tint);
    g.drawFittedText(role,roleRow,juce::Justification::centredLeft,1,.62f);
    g.setColour(headingColour);g.setFont(juce::Font(juce::FontOptions(13.0f,juce::Font::bold)));
    g.drawText(title,text,juce::Justification::centredLeft,true);
   }else{
    g.setFont(juce::Font(juce::FontOptions(12.0f,juce::Font::bold)));
    g.drawText(role+": "+title+(detail.isNotEmpty()?" | "+detail:juce::String{}),text,juce::Justification::centredLeft,true);
   }
  }else if(trackCompact){
   if(tall){
    if(text.getHeight()>=65)drawHierarchyGlyph(g,kind,text.removeFromTop(21).toFloat().reduced(1,1),tint.withAlpha(dormant?.45f:.90f));
    g.setColour(headingColour);
    auto top=text.removeFromTop(text.getHeight()/2+2);
    g.setFont(juce::Font(juce::FontOptions(15.0f,juce::Font::bold)));
    g.drawText(title,top,juce::Justification::centred,true);
    g.setColour(dormant?juce::Colour(0xffabb7be):tint);
    g.setFont(juce::Font(juce::FontOptions(10.5f)));
    g.drawText(detail,text,juce::Justification::centred,true);
   }else{
    g.setFont(juce::Font(juce::FontOptions(12.0f,juce::Font::bold)));
    g.drawFittedText(title+(dormant?"-":"+"),getLocalBounds().reduced(2,3),juce::Justification::centred,1,0.70f);
   }
  }else if(tall){
   auto top=text.removeFromTop(text.getHeight()/2+2);
   g.setFont(juce::Font(juce::FontOptions(15.0f,juce::Font::bold)));
   g.drawText(title,top,juce::Justification::centredLeft,true);
   g.setColour(dormant?juce::Colour(0xffa8b3ba):tint);
   g.setFont(juce::Font(juce::FontOptions(12.0f)));
   g.drawText(detail,text,juce::Justification::centredLeft,true);
  }else{
   g.setFont(juce::Font(juce::FontOptions(12.5f,juce::Font::bold)));
   g.drawText(title+(detail.isNotEmpty()?" | "+detail:juce::String{}),text,juce::Justification::centredLeft,true);
  }
 }
};


// Compact sentence-case commands for the draft workspace only.
class HierarchyAction final:public juce::TextButton {
 bool primary=false,destructive=false;
public:
 HierarchyAction()=default;
 explicit HierarchyAction(const juce::String& text):juce::TextButton(text){}
 void setEmphasis(bool important,bool danger=false){primary=important;destructive=danger;repaint();}
 void paintButton(juce::Graphics& g,bool hovered,bool pressed)override{
  const bool selected=getToggleState(),available=isEnabled();
  auto r=getLocalBounds().toFloat().reduced(.7f);
  auto accent=destructive?juce::Colour(0xffe6a89e):juce::Colour(0xffe9c18c);
  auto face=juce::Colour(0xff273139);
  if(available&&(primary||selected))face=face.interpolatedWith(accent,selected?.21f:.12f);
  if(available&&hovered)face=face.brighter(.07f);
  if(pressed)face=face.darker(.14f);
  g.setColour(face);g.fillRoundedRectangle(r,4.0f);
  g.setColour(available&&(primary||selected||destructive)?accent.withAlpha(.8f):juce::Colour(0xff4a5862).withAlpha(available?.85f:.4f));
  g.drawRoundedRectangle(r.reduced(.4f),4.0f,selected?1.5f:.8f);
  if(hasKeyboardFocus(false)){g.setColour(juce::Colours::white.withAlpha(.85f));g.drawRoundedRectangle(r.reduced(2.0f),3.0f,1.0f);}
  g.setColour(available?juce::Colour(0xffecf0f2):juce::Colour(0xff89959d));
  g.setFont(juce::Font(juce::FontOptions(13.0f,primary||selected?juce::Font::bold:juce::Font::plain)));
  g.drawText(getButtonText(),getLocalBounds().reduced(5,1),juce::Justification::centred,true);
 }
};
