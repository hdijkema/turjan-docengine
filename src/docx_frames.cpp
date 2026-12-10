// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <algorithm>
#include <charconv>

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
// Select DrawingML text boxes from supported alternate-content choices. Deferred
// conversion waits until the parent source paragraph owns its stable position.
bool Reader::text_frame(Node drawing,Position at) {
    const auto anchor=element(drawing,"anchor",wp);if(!anchor) return false;
    const auto graphic=element(anchor,"graphic",a),data=element(graphic,"graphicData",a),shape=element(data,"wsp",wps);
    if(!shape || std::string_view(data.attribute("uri").value())!=wps) return false;
    const auto horizontal=element(anchor,"positionH",wp),vertical=element(anchor,"positionV",wp);
    if(std::string_view(horizontal.attribute("relativeFrom").value())!="page" || std::string_view(vertical.attribute("relativeFrom").value())!="page" || !element(anchor,"wrapNone",wp)) {
        context.issue("text-frame-placement",context.part,"Only page-relative nonwrapping text frames are supported");return true;
    }
    const auto properties=element(shape,"spPr",wps),body=element(shape,"bodyPr",wps);
    const auto preset=element(properties,"prstGeom",a),transform=element(properties,"xfrm",a);
    bool unsupported_shape=!preset || std::string_view(preset.attribute("prst").value())!="rect" || !element(properties,"noFill",a);
    for(auto property:properties.children()) if(property!=preset && property!=transform && property!=element(properties,"noFill",a)) unsupported_shape=true;
    for(const auto* name:{"rot","flipH","flipV"}) if(transform.attribute(name) && integer_text(transform.attribute(name).value())) unsupported_shape=true;
    if(element(preset,"avLst",a).first_child()) unsupported_shape=true;
    if(unsupported_shape) {
        context.issue("text-frame-shape",context.part,"Text frame rotation/fill/outline requires a later profile");return true;
    }
    for(const auto* name:{"lIns","tIns","rIns","bIns"}) if(body.attribute(name) && integer_text(body.attribute(name).value())) {
        context.issue("text-frame-padding",context.part,"Nonzero text frame padding");return true;
    }
    if(body.first_child() || (body.attribute("numCol") && integer_text(body.attribute("numCol").value())!=1) ||
       (body.attribute("wrap") && std::string_view(body.attribute("wrap").value())!="square")) {
        context.issue("text-frame-flow",context.part,"Autofit, multiple columns or unwrapped frame text requires a later profile");return true;
    }
    if((body.attribute("vert") && std::string_view(body.attribute("vert").value())!="horz") ||
       (body.attribute("anchor") && std::string_view(body.attribute("anchor").value())!="t")) {
        context.issue("text-frame-direction",context.part,"Only horizontal top-aligned frame text is supported");return true;
    }
    const auto size=element(anchor,"extent",wp);FrameGeometry geometry;geometry.relative_to_page=true;
    geometry.x=twips(integer_text(element(horizontal,"posOffset",wp).text().as_string()));geometry.y=twips(integer_text(element(vertical,"posOffset",wp).text().as_string()));
    geometry.width=twips(integer_text(size.attribute("cx").value()));geometry.height=twips(integer_text(size.attribute("cy").value()));
    if(geometry.width<=0 || geometry.height<=0) throw std::invalid_argument("Empty text frame");
    const auto z=integer_text(anchor.attribute("relativeHeight").value());if(z<0 || z>2147483647) throw std::invalid_argument("Invalid text frame stacking order");geometry.z_order=static_cast<std::int32_t>(z);
    const auto content=child(element(shape,"txbx",wps),"txbxContent");if(!content) throw std::invalid_argument("Text frame lacks owned content");
    const auto bookmark=id(),object=id(),owner=id();
    state.bookmarks.push_back({bookmark,"_TurjanFrame"+std::to_string(object),{{at},{at}}});
    state.stories.push_back({owner,StoryKind::text_box,object,{}});state.objects.push_back({object,AnchoredKind::text_box,bookmark,owner,geometry});
    pending_frames.push_back({object,content});return true;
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
        auto p=anchor.append_child(("wp:"+std::string(name)).c_str());p.append_attribute("relativeFrom")="page";
        p.append_child("wp:posOffset").text().set(std::int64_t(value)*635);
    }
    auto extent=anchor.append_child("wp:extent");extent.append_attribute("cx").set_value(std::int64_t(object.geometry.width)*635);extent.append_attribute("cy").set_value(std::int64_t(object.geometry.height)*635);
    anchor.append_child("wp:wrapNone");auto identity=anchor.append_child("wp:docPr");identity.append_attribute("id").set_value(object.id);identity.append_attribute("name")="Text box";
    anchor.append_child("wp:cNvGraphicFramePr");auto data=anchor.append_child("a:graphic").append_child("a:graphicData");data.append_attribute("uri")=wps;
    auto shape=data.append_child("wps:wsp");shape.append_child("wps:cNvSpPr").append_attribute("txBox")=1;
    auto properties=shape.append_child("wps:spPr"),transform=properties.append_child("a:xfrm"),offset=transform.append_child("a:off");offset.append_attribute("x")=0;offset.append_attribute("y")=0;
    auto size=transform.append_child("a:ext");size.append_attribute("cx").set_value(std::int64_t(object.geometry.width)*635);size.append_attribute("cy").set_value(std::int64_t(object.geometry.height)*635);
    auto preset=properties.append_child("a:prstGeom");preset.append_attribute("prst")="rect";preset.append_child("a:avLst");properties.append_child("a:noFill");
    auto content=add(shape.append_child("wps:txbx"),"txbxContent");story(content,object.content,object.geometry.width);
    auto body=shape.append_child("wps:bodyPr");body.append_attribute("vert")="horz";body.append_attribute("wrap")="square";body.append_attribute("anchor")="t";
    for(const auto* name:{"lIns","tIns","rIns","bIns"}) body.append_attribute(name)=0;
}
}
