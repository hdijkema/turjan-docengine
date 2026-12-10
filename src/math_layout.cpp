// SPDX-License-Identifier: LGPL-3.0-or-later
#include "math_layout.h"
#include <utf8proc.h>
#include <algorithm>
namespace turjan::detail {
namespace {
// Mathematical alphanumeric code points select real italic math outlines while
// operators, digits and upright function names retain their proper glyphs.
std::string display(std::string_view text,bool normal) {
    if(normal) return std::string(text);
    std::string result;std::size_t offset=0;
    while(offset<text.size()) {
        utf8proc_int32_t value=0;const auto bytes=utf8proc_iterate(reinterpret_cast<const utf8proc_uint8_t*>(text.data()+offset),text.size()-offset,&value);offset+=bytes;
        if(value>='A' && value<='Z') value=0x1d434+value-'A';
        else if(value>='a' && value<='z') value=value=='h' ? 0x210e : 0x1d44e+value-'a';
        else if(value==0x3c6) value=0x1d711;
        if(value=='=' || value=='+' || value==0x22c5) result+=' ';
        utf8proc_uint8_t encoded[4];const auto count=utf8proc_encode_char(value,encoded);result.append(reinterpret_cast<const char*>(encoded),count);
        if(value=='=' || value=='+' || value==0x22c5) result+=' ';
    }
    return result;
}
void append(MathBox& box,MathBox child,double gap=0) {
    box.width+=gap;
    for(auto& run:child.runs) {run.x+=box.width;box.runs.push_back(std::move(run));}
    for(auto& rule:child.rules) {rule.x+=box.width;box.rules.push_back(rule);}
    box.width+=child.width;box.ascent=std::max(box.ascent,child.ascent);box.descent=std::max(box.descent,child.descent);
}
// Resolve complete graphemes against the same immutable font fallback sequence.
MathBox text_box(std::string text,const FontBinding& font,const CharacterStyle& style) {
    for(const auto& face:font.faces) {
        auto shaped=shape_run(face,text,style.size);
        if(!shaped.missing_clusters.empty()) continue;
        MathBox box;box.ascent=shaped.ascender;box.descent=-shaped.descender;
        for(const auto& glyph:shaped.glyphs) box.width+=glyph.advance_x;
        box.runs.push_back({0,std::move(shaped),0,style,0,1,true});return box;
    }
    throw std::invalid_argument("No supplied font covers mathematical expression");
}
}
// Recursive boxes retain semantic grouping. Radical overbars and the radicand
// share one baseline; all resulting runs are generated ink for one source atom.
MathBox shape_math(const MathNode& node,const FontBinding& font,CharacterStyle style) {
    style.bold=false;style.italic=false;style.script=ScriptPosition::normal;
    if(node.kind==MathKind::text) return text_box(display(node.text,node.normal),font,style);
    MathBox result;
    if(node.kind==MathKind::sequence) {
        for(const auto& child:node.children) append(result,shape_math(child,font,style));
    } else if(node.kind==MathKind::radical) {
        auto operand=shape_math(node.children.front(),font,style);auto radical=text_box("\xe2\x88\x9a",font,style);
        const auto start=radical.width;append(result,std::move(radical));append(result,std::move(operand));
        const auto thickness=std::max(5.,style.size/24.);const auto height=std::max(style.size*.72,result.ascent-thickness*2);
        result.rules.push_back({start,-height,result.width-start,thickness,style.color});result.ascent=std::max(result.ascent,height+thickness);
    } else if(node.kind==MathKind::delimiter) {
        append(result,text_box("(",font,style));append(result,shape_math(node.children.front(),font,style));append(result,text_box(")",font,style));
    } else {
        append(result,shape_math(node.children[0],font,style));append(result,shape_math(node.children[1],font,style),style.size/6.);
    }
    return result;
}
}
