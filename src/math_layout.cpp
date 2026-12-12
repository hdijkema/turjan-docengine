// SPDX-License-Identifier: LGPL-3.0-or-later
#include "math_layout.h"
#include <utf8proc.h>
#include <algorithm>
#include <hb.h>
#include <hb-ot.h>
#include <cmath>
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
// Each temporary HB font borrows immutable bytes retained by FontBinding. MATH
// metrics and real variant glyphs use the same face/index/axes as normal shaping.
struct MathFont {
    std::unique_ptr<hb_blob_t,decltype(&hb_blob_destroy)> blob{nullptr,hb_blob_destroy};
    std::unique_ptr<hb_face_t,decltype(&hb_face_destroy)> face{nullptr,hb_face_destroy};
    std::unique_ptr<hb_font_t,decltype(&hb_font_destroy)> font{nullptr,hb_font_destroy};
    double scale;
    MathFont(const FontFace& input,Twips size):scale(double(size)/input.units_per_em()) {
        const auto bytes=input.bytes();blob.reset(hb_blob_create(reinterpret_cast<const char*>(bytes.data()),static_cast<unsigned>(bytes.size()),HB_MEMORY_MODE_READONLY,nullptr,nullptr));
        face.reset(hb_face_create(blob.get(),input.index()));font.reset(hb_font_create(face.get()));hb_ot_font_set_funcs(font.get());
        hb_font_set_scale(font.get(),input.units_per_em(),input.units_per_em());
        std::vector<hb_variation_t> axes;for(const auto& axis:input.variations()) axes.push_back({axis.tag,axis.value});
        if(!axes.empty()) hb_font_set_variations(font.get(),axes.data(),static_cast<unsigned>(axes.size()));
    }
    double metric(hb_ot_math_constant_t key,double fallback) const {
        if(!hb_ot_math_has_data(face.get())) return fallback;
        return hb_ot_math_get_constant(font.get(),key)*scale;
    }
};
// Place a child at its own baseline without changing source/caret coordinates.
void place_box(MathBox& box,MathBox child,double x,double baseline) {
    for(auto& run:child.runs) {run.x+=x;run.baseline_shift+=baseline;box.runs.push_back(std::move(run));}
    for(auto rule:child.rules) {rule.x+=x;rule.y+=baseline;box.rules.push_back(rule);}
    box.width=std::max(box.width,x+child.width);box.ascent=std::max(box.ascent,child.ascent-baseline);box.descent=std::max(box.descent,child.descent+baseline);
}
// Resolve exact outlines, measuring ink rather than the face's global ascent.
// A stretch request selects an actual vertical MATH variant, never scaled pixels.
MathBox text_box(std::string text,const FontBinding& font,const CharacterStyle& style,double stretch=0) {
    for(const auto& face:font.faces) {
        auto shaped=shape_run(face,text,style.size);
        if(!shaped.missing_clusters.empty()) continue;
        MathFont metrics(face,style.size);
        if(stretch>0 && shaped.glyphs.size()==1 && hb_ot_math_has_data(metrics.face.get())) {
            unsigned count=hb_ot_math_get_glyph_variants(metrics.font.get(),shaped.glyphs[0].id,HB_DIRECTION_TTB,0,nullptr,nullptr);
            std::vector<hb_ot_math_glyph_variant_t> variants(count);
            if(count) hb_ot_math_get_glyph_variants(metrics.font.get(),shaped.glyphs[0].id,HB_DIRECTION_TTB,0,&count,variants.data());
            for(const auto& variant:variants) {
                shaped.glyphs[0].id=variant.glyph;
                shaped.glyphs[0].advance_x=hb_font_get_glyph_h_advance(metrics.font.get(),variant.glyph)*metrics.scale;
                if(variant.advance*metrics.scale>=stretch) break;
            }
        }
        MathBox box;double x=0;
        for(const auto& glyph:shaped.glyphs) {
            hb_glyph_extents_t ink{};
            if(hb_font_get_glyph_extents(metrics.font.get(),glyph.id,&ink)) {
                box.ascent=std::max(box.ascent,(ink.y_bearing*metrics.scale)+glyph.offset_y);
                box.descent=std::max(box.descent,-(ink.y_bearing+ink.height)*metrics.scale-glyph.offset_y);
            }
            x+=glyph.advance_x;
        }
        box.width=x;box.runs.push_back({0,std::move(shaped),0,style,0,1,true});return box;
    }
    throw std::invalid_argument("No supplied font covers mathematical expression");
}
}
// Semantic boxes share real font metrics with bitmap/PDF. Baseline shifts and
// rules reserve their complete height, while layout retains one atomic source slot.
MathBox shape_math(const MathNode& node,const FontBinding& font,CharacterStyle style) {
    style.bold=false;style.italic=false;style.script=ScriptPosition::normal;
    if(node.kind==MathKind::text) return text_box(display(node.text,node.normal),font,style);
    MathFont metrics(font.faces.front(),style.size);
    const auto axis=metrics.metric(HB_OT_MATH_CONSTANT_AXIS_HEIGHT,style.size*.25);
    MathBox result;
    if(node.kind==MathKind::sequence || node.kind==MathKind::display_equation) {
        for(const auto& child:node.children) append(result,shape_math(child,font,style));
    } else if(node.kind==MathKind::superscript || node.kind==MathKind::subscript) {
        auto base=shape_math(node.children[0],font,style);auto smaller=style;
        const auto percent=hb_ot_math_has_data(metrics.face.get()) ? hb_ot_math_get_constant(metrics.font.get(),HB_OT_MATH_CONSTANT_SCRIPT_PERCENT_SCALE_DOWN) : 70;
        smaller.size=std::max<Twips>(1,static_cast<Twips>(std::lround(style.size*percent/100.)));
        auto script=shape_math(node.children[1],font,smaller);const auto x=base.width;
        const auto offset=node.kind==MathKind::superscript ? -std::max(metrics.metric(HB_OT_MATH_CONSTANT_SUPERSCRIPT_SHIFT_UP,style.size*.4),script.descent+metrics.metric(HB_OT_MATH_CONSTANT_SUPERSCRIPT_BOTTOM_MIN,style.size*.1)) :
            std::max(metrics.metric(HB_OT_MATH_CONSTANT_SUBSCRIPT_SHIFT_DOWN,style.size*.2),script.ascent-metrics.metric(HB_OT_MATH_CONSTANT_SUBSCRIPT_TOP_MAX,style.size*.4));
        place_box(result,std::move(base),0,0);place_box(result,std::move(script),x,offset);
        result.width+=metrics.metric(HB_OT_MATH_CONSTANT_SPACE_AFTER_SCRIPT,style.size*.04);
    } else if(node.kind==MathKind::fraction) {
        auto smaller=style;smaller.size=std::max<Twips>(1,style.size*8/10);
        auto numerator=shape_math(node.children[0],font,smaller),denominator=shape_math(node.children[1],font,smaller);
        const auto thickness=std::max(1.,metrics.metric(HB_OT_MATH_CONSTANT_FRACTION_RULE_THICKNESS,style.size/24.));
        const auto up=std::max(metrics.metric(HB_OT_MATH_CONSTANT_FRACTION_NUMERATOR_SHIFT_UP,style.size*.4),axis+thickness/2+metrics.metric(HB_OT_MATH_CONSTANT_FRACTION_NUMERATOR_GAP_MIN,style.size*.1)+numerator.descent);
        const auto down=std::max(metrics.metric(HB_OT_MATH_CONSTANT_FRACTION_DENOMINATOR_SHIFT_DOWN,style.size*.4),denominator.ascent-axis+thickness/2+metrics.metric(HB_OT_MATH_CONSTANT_FRACTION_DENOMINATOR_GAP_MIN,style.size*.1));
        const auto width=std::max(numerator.width,denominator.width)+style.size*.2;
        const auto nx=(width-numerator.width)/2,dx=(width-denominator.width)/2;
        place_box(result,std::move(numerator),nx,-up);place_box(result,std::move(denominator),dx,down);result.width=width;
        result.rules.push_back({0,-axis,width,thickness,style.color});
    } else if(node.kind==MathKind::equation_array) {
        std::vector<MathBox> rows;double width=0,total=0;
        const auto gap=std::max(style.size*.15,metrics.metric(HB_OT_MATH_CONSTANT_STACK_GAP_MIN,style.size*.2));
        for(const auto& child:node.children) {
            auto row=shape_math(child,font,style);
            if(row.runs.empty()) {
                const auto natural=shape_run(font.faces.front(),"",style.size);
                row.ascent=natural.ascender+natural.line_gap/2;row.descent=-natural.descender+natural.line_gap/2;
            }
            width=std::max(width,row.width);total+=row.ascent+row.descent;rows.push_back(std::move(row));
        }
        total+=gap*(rows.size()-1);double top=-axis-total/2;
        for(auto& row:rows) {const auto height=row.ascent+row.descent;const auto x=(width-row.width)/2;const auto baseline=top+row.ascent;place_box(result,std::move(row),x,baseline);top+=height+gap;}
        result.width=width;
    } else if(node.kind==MathKind::radical || node.kind==MathKind::indexed_root) {
        auto operand=shape_math(node.children.back(),font,style);
        const auto gap=metrics.metric(HB_OT_MATH_CONSTANT_RADICAL_VERTICAL_GAP,style.size*.1);
        const auto thickness=std::max(1.,metrics.metric(HB_OT_MATH_CONSTANT_RADICAL_RULE_THICKNESS,style.size/24.));
        auto radical=text_box("\xe2\x88\x9a",font,style,operand.ascent+operand.descent+gap+thickness);
        double degree_width=0;
        if(node.kind==MathKind::indexed_root) {
            auto smaller=style;smaller.size=std::max<Twips>(1,style.size*6/10);auto degree=shape_math(node.children[0],font,smaller);
            degree_width=degree.width*.6;place_box(result,std::move(degree),0,-operand.ascent*.7);
        }
        const auto x=degree_width+radical.width;const auto baseline=operand.descent-radical.descent;
        place_box(result,std::move(radical),degree_width,baseline);place_box(result,std::move(operand),x,0);
        const auto height=std::max(style.size*.65,result.ascent+gap);
        result.rules.push_back({x,-height,result.width-x,thickness,style.color});result.ascent=std::max(result.ascent,height+thickness);
    } else if(node.kind==MathKind::delimiter) {
        auto operand=shape_math(node.children.front(),font,style);
        const auto extent=2*std::max(operand.ascent-axis,operand.descent+axis);
        auto left=text_box("(",font,style,extent),right=text_box(")",font,style,extent);
        const auto lshift=(left.ascent-left.descent)/2-axis,rshift=(right.ascent-right.descent)/2-axis;
        const auto x=left.width,rx=x+operand.width;
        place_box(result,std::move(left),0,lshift);place_box(result,std::move(operand),x,0);place_box(result,std::move(right),rx,rshift);
    } else {
        append(result,shape_math(node.children[0],font,style));append(result,shape_math(node.children[1],font,style),style.size/6.);
    }
    return result;
}
}
