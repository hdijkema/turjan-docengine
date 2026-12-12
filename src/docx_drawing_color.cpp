// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <algorithm>
#include <cmath>
namespace turjan::docx {
namespace {
constexpr const char* drawing="http://schemas.openxmlformats.org/drawingml/2006/main";
double hue(double a,double b,double h) {
    if(h<0) h+=1;if(h>1) h-=1;
    if(h<1./6) return a+(b-a)*6*h;
    if(h<.5) return b;
    if(h<2./3) return a+(b-a)*(2./3-h)*6;
    return a;
}
}
// Package theme references flatten to explicit RGB appearance. Only supported
// opaque HSL luminance transforms are admitted; no live theme is implied.
std::uint32_t read_drawing_color(Node fill,Context& context) {
    Node source;
    for(auto node:fill.children()) if(node.type()==pugi::node_element) {
        if(source) {context.issue("drawing-color",context.part,"Multiple solid colors");return 0x1000000;}
        source=node;
    }
    const auto kind=local(source.name());std::uint32_t rgb=0x1000000;
    if(uri(source,source.name())!=drawing) {context.issue("drawing-color",context.part,"Unknown drawing color namespace");return rgb;}
    if(kind=="srgbClr") rgb=read_color(source.attribute("val").value());
    else if(kind=="schemeClr") {
        std::string key=source.attribute("val").value();
        if(key=="tx1") key="dk1";else if(key=="bg1") key="lt1";else if(key=="tx2") key="dk2";else if(key=="bg2") key="lt2";
        const auto color=context.theme_colors.find(key);
        if(color==context.theme_colors.end()) {context.issue("drawing-theme-color",context.part,"Missing theme RGB for drawing color");return rgb;}
        rgb=color->second;
        context.issue("drawing-theme-color",context.part,"Drawing theme color normalized to explicit RGB appearance",DocxIssueKind::information);
    } else {context.issue("drawing-color",context.part,"Unsupported drawing color kind");return rgb;}
    if(rgb>0xffffff) {context.issue("drawing-color",context.part,"Missing explicit drawing RGB");return rgb;}
    const double r=((rgb>>16)&255)/255.,g=((rgb>>8)&255)/255.,b=(rgb&255)/255.;
    const auto high=std::max({r,g,b}),low=std::min({r,g,b}),delta=high-low;
    double light=(high+low)/2,saturation=0,h=0;
    if(delta>0) {
        saturation=light>.5 ? delta/(2-high-low) : delta/(high+low);
        h=high==r ? (g-b)/delta+(g<b ? 6 : 0) : high==g ? (b-r)/delta+2 : (r-g)/delta+4;h/=6;
    }
    for(auto transform:source.children()) if(transform.type()==pugi::node_element) {
        const auto name=local(transform.name());const auto amount=number(transform.attribute("val").value());
        if(amount<0 || amount>100000 || uri(transform,transform.name())!=drawing) throw std::invalid_argument("Invalid drawing color transform");
        const auto factor=amount/100000.;
        if(name=="lumMod") light*=factor;
        else if(name=="lumOff") light+=factor;
        else context.issue("drawing-color-transform",context.part,"Unsupported drawing color transform");
        light=std::clamp(light,0.,1.);
    }
    const auto high_channel=light<.5 ? light*(1+saturation) : light+saturation-light*saturation;
    const auto low_channel=2*light-high_channel;
    auto channel=[&](double value) {return static_cast<std::uint32_t>(std::lround(std::clamp(value,0.,1.)*255));};
    if(!saturation) return channel(light)*0x10101;
    return (channel(hue(low_channel,high_channel,h+1./3))<<16) | (channel(hue(low_channel,high_channel,h))<<8) | channel(hue(low_channel,high_channel,h-1./3));
}
}
