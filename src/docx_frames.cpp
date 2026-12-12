// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <map>

namespace turjan::docx {
namespace {
constexpr const char* wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing";
constexpr const char* wps="http://schemas.microsoft.com/office/word/2010/wordprocessingShape";
constexpr const char* a="http://schemas.openxmlformats.org/drawingml/2006/main";
Node element(Node parent,std::string_view name,std::string_view space) {
    for(auto n:parent.children()) if(local(n.name())==name && uri(n,n.name())==space) return n;
    return {};
}
std::int64_t integer_text(std::string_view text) {
    std::int64_t result{};const auto parsed=std::from_chars(text.data(),text.data()+text.size(),result);
    if(parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size()) throw std::invalid_argument("Invalid frame integer");return result;
}
Twips twips(std::int64_t emu) {
    if(emu<-std::int64_t(10000000)*635 || emu>std::int64_t(10000000)*635) throw std::invalid_argument("Frame extent outside profile");
    return static_cast<Twips>((emu+(emu>=0 ? 317 : -317))/635);
}
}
// Select modern rectangular frames and retain their editable child story. Only
// explicit offset placement, horizontal text and a solid rectangular outline enter.
bool Reader::text_frame(Node drawing,Position at) {
    const auto anchor=element(drawing,"anchor",wp);if(!anchor) return false;
    const auto data=element(element(anchor,"graphic",a),"graphicData",a),shape=element(data,"wsp",wps);
    if(!shape || std::string_view(data.attribute("uri").value())!=wps) return false;
    const auto h=element(anchor,"positionH",wp),v=element(anchor,"positionV",wp);
    const auto hx=std::string_view(h.attribute("relativeFrom").value()),vy=std::string_view(v.attribute("relativeFrom").value());
    const bool page=hx=="page" && vy=="page";
    const bool margin=hx=="margin" && vy=="margin";
    if(!page && !margin && !(hx=="column" && vy=="paragraph")) {context.issue("text-frame-placement",context.part,"Unsupported frame coordinate origin");return true;}
    FrameGeometry g;g.relative_to_page=page;g.relative_to_margin=margin;
    if(element(anchor,"wrapSquare",wp)) g.wrap=Wrap::square;
    else if(!element(anchor,"wrapNone",wp)) {context.issue("text-frame-flow",context.part,"Unsupported frame wrapping");return true;}
    const auto properties=element(shape,"spPr",wps),body=element(shape,"bodyPr",wps);
    const auto preset=element(properties,"prstGeom",a),transform=element(properties,"xfrm",a);
    if(!preset || std::string_view(preset.attribute("prst").value())!="rect" || element(preset,"avLst",a).first_child()) {context.issue("text-frame-shape",context.part,"Nonrectangular text frame");return true;}
    const auto fill=element(properties,"solidFill",a),outline=element(properties,"ln",a);
    if(fill) g.background=read_drawing_color(fill,context);
    else if(!element(properties,"noFill",a)) {context.issue("text-frame-shape",context.part,"Unsupported frame fill");return true;}
    if(outline && !element(outline,"noFill",a)) {
        g.border={BorderLine::solid,std::max<Twips>(1,twips(integer_text(outline.attribute("w").value()))),0};
        if(auto color=element(outline,"solidFill",a)) g.border.color=read_drawing_color(color,context);
    }
    const auto effects=element(properties,"effectLst",a),extensions=element(properties,"extLst",a);
    for(auto extension:extensions.children()) if(extension.type()==pugi::node_element) {
        bool hidden=false;unsigned count=0;
        for(auto effect:extension.children()) if(effect.type()==pugi::node_element) {++count;if(local(effect.name())=="hiddenEffects" && uri(effect,effect.name())=="http://schemas.microsoft.com/office/drawing/2010/main") hidden=true;}
        if(!hidden || count!=1) context.issue("text-frame-shape",context.part,"Unsupported frame extension");
        else context.issue("hidden-frame-effects",context.part,"Inactive hidden frame effects normalized",DocxIssueKind::information);
    }
    for(auto effect:effects.children()) if(effect.type()==pugi::node_element) context.issue("text-frame-shape",context.part,"Visible frame effects require a later profile");
    for(auto property:properties.children()) if(property.type()==pugi::node_element && property!=effects && property!=extensions && property!=preset && property!=transform && property!=fill && property!=outline && property!=element(properties,"noFill",a)) context.issue("text-frame-shape",context.part,"Unsupported frame shape property");
    g.flip_horizontal=transform.attribute("flipH") && integer_text(transform.attribute("flipH").value())==1;
    if(transform.attribute("flipH") && integer_text(transform.attribute("flipH").value())!=0 && !g.flip_horizontal) throw std::invalid_argument("Invalid frame reflection");
    if(g.flip_horizontal && std::string_view(body.attribute("upright").value())!="1") context.issue("text-frame-direction",context.part,"Reflected frame requires upright text");
    for(const auto* name:{"rot","flipV"}) if(transform.attribute(name) && integer_text(transform.attribute(name).value())) context.issue("text-frame-shape",context.part,"Rotated or flipped text frame");
    for(auto child:body.children()) if(child.type()==pugi::node_element && (local(child.name())!="noAutofit" || uri(child,child.name())!=a || child.first_child())) context.issue("text-frame-flow",context.part,"Autofit frame");
    if( (body.attribute("numCol") && integer_text(body.attribute("numCol").value())!=1) ||
       (body.attribute("wrap") && std::string_view(body.attribute("wrap").value())!="square")) context.issue("text-frame-flow",context.part,"Autofit or multicolumn frame");
    if((body.attribute("vert") && std::string_view(body.attribute("vert").value())!="horz") ||
       (body.attribute("anchor") && std::string_view(body.attribute("anchor").value())!="t")) context.issue("text-frame-direction",context.part,"Nonhorizontal or non-top-aligned frame");
    g.x=twips(integer_text(element(h,"posOffset",wp).text().as_string()));g.y=twips(integer_text(element(v,"posOffset",wp).text().as_string()));
    const auto size=element(anchor,"extent",wp);g.width=twips(integer_text(size.attribute("cx").value()));g.height=twips(integer_text(size.attribute("cy").value()));
    auto dimension=[&](Node n,const char* key) {return n.attribute(key) ? twips(integer_text(n.attribute(key).value())) : 0;};
    g.inset_left=dimension(body,"lIns");g.inset_top=dimension(body,"tIns");g.inset_right=dimension(body,"rIns");g.inset_bottom=dimension(body,"bIns");
    g.wrap_left=dimension(anchor,"distL");g.wrap_top=dimension(anchor,"distT");g.wrap_right=dimension(anchor,"distR");g.wrap_bottom=dimension(anchor,"distB");
    const auto z=integer_text(anchor.attribute("relativeHeight").value());if(z<0 || z>2147483647) throw std::invalid_argument("Invalid frame stacking order");g.z_order=static_cast<std::int32_t>(z);
    const auto content=child(element(shape,"txbx",wps),"txbxContent");if(!content) throw std::invalid_argument("Frame lacks text content");
    const auto bookmark=id(),object=id(),owner=id();
    state.bookmarks.push_back({bookmark,"_TurjanFrame"+std::to_string(object),{{at},{at}}});
    state.stories.push_back({owner,StoryKind::text_box,object,{}});state.objects.push_back({object,AnchoredKind::text_box,bookmark,owner,g});
    pending_frames.push_back({object,content});return true;
}
// Read the legacy VML rectangle as the same canonical frame, never opaque XML.
// Style numbers require physical units; arbitrary shapes/scripts/effects reject.
bool Reader::legacy_frame(Node pict,Position at) {
    constexpr const char* vml="urn:schemas-microsoft-com:vml";
    const auto shape=element(pict,"rect",vml),box=element(shape,"textbox",vml);const auto content=child(box,"txbxContent");
    if(!shape || !content) {context.issue("legacy-frame",context.part,"Unsupported VML picture/shape");return false;}
    auto trim=[](std::string_view value) {while(!value.empty() && value.front()==' ') value.remove_prefix(1);while(!value.empty() && value.back()==' ') value.remove_suffix(1);return value;};
    auto units=[&](std::string_view value) {
        value=trim(value);double n=0;const auto parsed=std::from_chars(value.data(),value.data()+value.size(),n);
        if(parsed.ec!=std::errc{} || !std::isfinite(n) || std::abs(n)>1000000) throw std::invalid_argument("Invalid VML physical size");
        const std::string_view suffix(parsed.ptr,value.data()+value.size()-parsed.ptr);
        const auto factor=suffix=="pt" ? 20. : suffix=="mm" ? 1440./25.4 : suffix=="cm" ? 1440./2.54 : suffix.empty() && n==0 ? 1. : 0.;
        if(!factor) throw std::invalid_argument("Unsupported VML size unit");return static_cast<Twips>(std::llround(n*factor));
    };
    std::map<std::string,std::string> css;std::string_view source=shape.attribute("style").value();
    while(!source.empty()) {const auto end=source.find(';');const auto item=source.substr(0,end);const auto colon=item.find(':');if(colon!=item.npos) css.emplace(trim(item.substr(0,colon)),trim(item.substr(colon+1)));if(end==source.npos) break;source.remove_prefix(end+1);}
    const std::string allowed=" position left text-align margin-left margin-top width height z-index visibility mso-wrap-style mso-wrap-distance-left mso-wrap-distance-top mso-wrap-distance-right mso-wrap-distance-bottom mso-position-horizontal-relative mso-position-vertical-relative v-text-anchor ";
    for(const auto& [key,value]:css) if(allowed.find(" "+key+" ")==std::string::npos) context.issue("legacy-frame-property",context.part,key);
    for(auto property:shape.children()) if(property!=box && !(local(property.name())=="wrap" && uri(property,property.name())=="urn:schemas-microsoft-com:office:word" && std::string_view(property.attribute("type").value())=="square")) context.issue("legacy-frame-shape",context.part,"Unsupported rectangle child");
    if(shape.attribute("fillcolor") || shape.attribute("strokecolor") || (shape.attribute("filled") && std::string_view(shape.attribute("filled").value())!="t")) context.issue("legacy-frame-shape",context.part,"Unsupported legacy fill/outline property");
    if(css["position"]!="absolute" || css["mso-position-horizontal-relative"]!="text" || css["mso-position-vertical-relative"]!="text") {context.issue("legacy-frame-placement",context.part,"Unsupported VML origin");return true;}
    FrameGeometry g;g.x=units(css["margin-left"]);g.y=units(css["margin-top"]);g.width=units(css["width"]);g.height=units(css["height"]);g.wrap=Wrap::square;g.background=0xffffff;
    if(css["mso-wrap-style"]!="square" || css["v-text-anchor"]!="top") context.issue("legacy-frame-flow",context.part,"Unsupported VML wrapping/alignment");
    g.wrap_left=units(css["mso-wrap-distance-left"]);g.wrap_top=units(css["mso-wrap-distance-top"]);g.wrap_right=units(css["mso-wrap-distance-right"]);g.wrap_bottom=units(css["mso-wrap-distance-bottom"]);
    if(std::string_view(shape.attribute("stroked").value())!="f") g.border={BorderLine::solid,10,0};
    std::string_view padding=box.attribute("inset").value();Twips* insets[]{&g.inset_left,&g.inset_top,&g.inset_right,&g.inset_bottom};
    for(auto out:insets) {const auto end=padding.find(',');*out=units(padding.substr(0,end));if(end==padding.npos) padding={};else padding.remove_prefix(end+1);}
    if(css.contains("z-index")) {const auto z=integer_text(css.at("z-index"));if(z<0 || z>2147483647) throw std::invalid_argument("Invalid VML stacking order");g.z_order=static_cast<std::int32_t>(z);}
    if(!padding.empty()) throw std::invalid_argument("Too many VML inset values");
    const auto bookmark=id(),object=id(),owner=id();state.bookmarks.push_back({bookmark,"_TurjanFrame"+std::to_string(object),{{at},{at}}});
    state.stories.push_back({owner,StoryKind::text_box,object,{}});state.objects.push_back({object,AnchoredKind::text_box,bookmark,owner,g});pending_frames.push_back({object,content});return true;
}
// Borrow XML only while its part document is alive. Nested paragraph conversion
// may grow registries; copy the pending node/ID before invoking ordinary stories.
void Reader::read_frames(ParagraphId anchor) {
    for(;;) {
        auto found=std::find_if(pending_frames.begin(),pending_frames.end(),[&](const auto& pending) {
            const auto& object=find_object(state,pending.object);
            const auto bookmark=std::find_if(state.bookmarks.begin(),state.bookmarks.end(),[&](const auto& b) {return b.id==object.anchor;});
            return bookmark->range.first.position.paragraph==anchor;
        });
        if(found==pending_frames.end()) return;
        const auto pending=*found;pending_frames.erase(found);const auto& object=find_object(state,pending.object);
        story(pending.content,object.content,0,object.geometry.width);
    }
}
// Serialize editable frame paragraphs and embedded pictures through the same
// scoped story writer; no opaque VML fallback or private source blob is retained.
void Writer::text_frame(Node parent,const AnchoredObject& object) {
    auto root=parent;while(root.parent().type()!=pugi::node_document) root=root.parent();
    if(!root.attribute("xmlns:wp")) root.append_attribute("xmlns:wp")=wp;
    if(!root.attribute("xmlns:a")) root.append_attribute("xmlns:a")=a;
    if(!root.attribute("xmlns:wps")) root.append_attribute("xmlns:wps")=wps;
    auto anchor=add(add(parent,"r"),"drawing").append_child("wp:anchor");
    for(const auto* name:{"distT","distB","distL","distR","simplePos","behindDoc"}) anchor.append_attribute(name)=0;
    anchor.append_attribute("relativeHeight")=object.geometry.z_order;
    for(const auto* name:{"locked","layoutInCell","allowOverlap"}) anchor.append_attribute(name)=1;
    auto position=anchor.append_child("wp:simplePos");position.append_attribute("x")=0;position.append_attribute("y")=0;
    for(const auto& [name,value]:{std::pair{"positionH",object.geometry.x},std::pair{"positionV",object.geometry.y}}) {
        auto p=anchor.append_child(("wp:"+std::string(name)).c_str());p.append_attribute("relativeFrom")=object.geometry.relative_to_margin ? "margin" : object.geometry.relative_to_page ? "page" : std::string_view(name)=="positionH" ? "column" : "paragraph";
        p.append_child("wp:posOffset").text().set(std::int64_t(value)*635);
    }
    auto extent=anchor.append_child("wp:extent");extent.append_attribute("cx").set_value(std::int64_t(object.geometry.width)*635);extent.append_attribute("cy").set_value(std::int64_t(object.geometry.height)*635);
    auto wrap=anchor.append_child(object.geometry.wrap==Wrap::square ? "wp:wrapSquare" : "wp:wrapNone");if(object.geometry.wrap==Wrap::square) wrap.append_attribute("wrapText")="bothSides";auto identity=anchor.append_child("wp:docPr");identity.append_attribute("id").set_value(object.id);identity.append_attribute("name")="Text box";
    anchor.append_child("wp:cNvGraphicFramePr");auto data=anchor.append_child("a:graphic").append_child("a:graphicData");data.append_attribute("uri")=wps;
    auto shape=data.append_child("wps:wsp");shape.append_child("wps:cNvSpPr").append_attribute("txBox")=1;
    auto properties=shape.append_child("wps:spPr"),transform=properties.append_child("a:xfrm"),offset=transform.append_child("a:off");offset.append_attribute("x")=0;offset.append_attribute("y")=0;
    if(object.geometry.flip_horizontal) transform.append_attribute("flipH")=1;
    auto size=transform.append_child("a:ext");size.append_attribute("cx").set_value(std::int64_t(object.geometry.width)*635);size.append_attribute("cy").set_value(std::int64_t(object.geometry.height)*635);
    auto preset=properties.append_child("a:prstGeom");preset.append_attribute("prst")="rect";preset.append_child("a:avLst");if(object.geometry.background==0x1000000) properties.append_child("a:noFill");
    else properties.append_child("a:solidFill").append_child("a:srgbClr").append_attribute("val")=write_color(object.geometry.background).c_str();
    if(object.geometry.border.line!=BorderLine::none) {auto outline=properties.append_child("a:ln");outline.append_attribute("w").set_value(std::int64_t(object.geometry.border.width)*635);outline.append_child("a:solidFill").append_child("a:srgbClr").append_attribute("val")=write_color(object.geometry.border.color).c_str();}
    auto content=add(shape.append_child("wps:txbx"),"txbxContent");story(content,object.content,object.geometry.width);
    auto body=shape.append_child("wps:bodyPr");body.append_attribute("vert")="horz";body.append_attribute("wrap")="square";body.append_attribute("anchor")="t";body.append_child("a:noAutofit");
    if(object.geometry.flip_horizontal) body.append_attribute("upright")=1;
    for(const auto& [name,amount]:{std::pair{"lIns",object.geometry.inset_left},std::pair{"tIns",object.geometry.inset_top},std::pair{"rIns",object.geometry.inset_right},std::pair{"bIns",object.geometry.inset_bottom}}) body.append_attribute(name).set_value(std::int64_t(amount)*635);
    for(const auto& [name,amount]:{std::pair{"distL",object.geometry.wrap_left},std::pair{"distT",object.geometry.wrap_top},std::pair{"distR",object.geometry.wrap_right},std::pair{"distB",object.geometry.wrap_bottom}}) anchor.attribute(name).set_value(std::int64_t(amount)*635);
}
}
