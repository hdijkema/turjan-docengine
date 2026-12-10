// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include "lodepng.h"
#include <algorithm>
#include <charconv>
#include <limits>

namespace turjan::docx {
namespace {
constexpr const char* wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing";
constexpr const char* drawing="http://schemas.openxmlformats.org/drawingml/2006/main";
constexpr const char* picture_uri="http://schemas.openxmlformats.org/drawingml/2006/picture";
constexpr const char* relationships="http://schemas.openxmlformats.org/officeDocument/2006/relationships";
// Select expanded names, never a document-controlled prefix alone.
Node element(Node parent,std::string_view name,std::string_view space) {
    for(auto node:parent.children()) if(local(node.name())==name && uri(node,node.name())==space) return node;
    return {};
}
std::string relationship(Node node,const char* name) {
    for(auto a:node.attributes()) if(local(a.name())==name && uri(node,a.name(),true)==relationships) return a.value();
    return {};
}
std::int64_t decimal(Node node,const char* name,std::int64_t fallback=0) {
    if(!node.attribute(name)) return fallback;
    const std::string_view text=node.attribute(name).value();std::int64_t result{};
    const auto parsed=std::from_chars(text.data(),text.data()+text.size(),result);
    if(parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size()) throw std::invalid_argument("Invalid drawing integer");
    return result;
}
Twips extent(Node node,const char* name) {
    const auto value=decimal(node,name);
    if(value<635 || value>std::int64_t(10000000)*635) throw std::invalid_argument("Invalid image physical extent");
    return static_cast<Twips>((value+317)/635);
}
// Inspect dimensions before allocation; cap metadata and the inflation budget.
std::shared_ptr<const ImageData> png_pixels(std::span<const std::uint8_t> bytes) {
    lodepng::State codec;unsigned width=0,height=0;
    if(lodepng_inspect(&width,&height,&codec,bytes.data(),bytes.size()) || !width || !height || width>8192 || height>8192 || std::uint64_t(width)*height>16000000)
        throw std::invalid_argument("Invalid or oversized embedded PNG");
    codec.decoder.read_text_chunks=0;codec.decoder.remember_unknown_chunks=0;
    codec.decoder.max_text_size=1024*1024;codec.decoder.max_icc_size=1024*1024;
    codec.decoder.zlibsettings.max_output_size=std::size_t(width)*height*8+height*8+1024;
    std::vector<unsigned char> rgba;
    const auto error=lodepng::decode(rgba,width,height,codec,bytes.data(),bytes.size());
    if(error) throw std::invalid_argument("Embedded PNG decoding failed");
    return std::make_shared<const ImageData>(width,height,rgba);
}
void drawing_namespaces(Node root) {
    root.append_attribute("xmlns:r")=relationships;root.append_attribute("xmlns:wp")=wp;
    root.append_attribute("xmlns:a")=drawing;root.append_attribute("xmlns:pic")=picture_uri;
}
}
// The header is one independent repeating story. Unsupported header variants
// remain explicit; external relationships are never opened or fetched.
void Reader::read_header(Node section) {
    bool found[2]{};state.different_first_header=child(section,"titlePg") && on(child(section,"titlePg"));
    for(auto ref:section.children()) if(is_word(ref,"headerReference")) {
        const auto type=attr(ref,"type");if(type!="default" && type!="first") {context.issue("header-variant",main_part,"Even page header");continue;}
        const auto kind=type=="first" ? 1 : 0;if(found[kind]) throw std::invalid_argument("Duplicate header variant");found[kind]=true;
        const auto identity=relationship(ref,"id");if(identity.empty()) throw std::invalid_argument("Header reference lacks relationship");
        const auto part=related(parts,main_part,"header",identity);if(part.empty()) throw std::invalid_argument("Missing header relationship");
        const auto types=xml(parts.at("[Content_Types].xml"));bool typed=false;
        for(auto entry:types.document_element().children()) if(std::string_view(entry.attribute("PartName").value())=="/"+part &&
            std::string_view(entry.attribute("ContentType").value())=="application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml") typed=true;
        if(!typed) throw std::invalid_argument("Invalid header content type");
        const auto document=xml(parts.at(part));if(!is_word(document.document_element(),"hdr")) throw std::invalid_argument("Invalid header root");
        const auto owner=id();if(kind) state.first_header=owner;else state.header=owner;
        state.header_distance=integer(child(section,"pgMar"),"header",720);state.stories.push_back({owner,StoryKind::header,owner,{}});
        const auto old=context.part;context.part=part;story(document.document_element(),owner);context.part=old;
    }
}
// A DrawingML inline picture owns one source atom and immutable decoded pixels.
// Non-identity transforms/crops/effects are reported instead of silently dropped.
bool Reader::picture(Node source,Position at) {
    const auto inline_node=element(source,"inline",wp);
    if(!inline_node) {context.issue("floating-picture",context.part,"Non-inline drawing");return false;}
    const auto graphic=element(inline_node,"graphic",drawing),data=element(graphic,"graphicData",drawing);
    const auto pic=element(data,"pic",picture_uri),fill=element(pic,"blipFill",picture_uri),blip=element(fill,"blip",drawing);
    if(!pic || !blip || std::string_view(data.attribute("uri").value())!=picture_uri) {context.issue("drawing-kind",context.part,"Non-picture DrawingML");return false;}
    const auto shape=element(pic,"spPr",picture_uri),transform=element(shape,"xfrm",drawing);
    const auto rotation=decimal(transform,"rot"),flip_h=decimal(transform,"flipH"),flip_v=decimal(transform,"flipV");
    const bool identity=(rotation==0 && !flip_h && !flip_v) || (rotation==10800000 && flip_h==1 && flip_v==1);
    if(!identity || element(fill,"srcRect",drawing) || element(shape,"effectLst",drawing) || element(shape,"effectDag",drawing)) {
        context.issue("picture-transform",context.part,"Picture crop, rotation or effects");return false;
    }
    for(auto node:blip.children()) if(local(node.name())!="extLst") context.issue("picture-effect",context.part,"Unsupported blip effect");
    for(auto node:shape.children()) if(local(node.name())!="xfrm" && local(node.name())!="prstGeom") context.issue("picture-effect",context.part,"Unsupported picture shape property");
    const auto preset=element(shape,"prstGeom",drawing);
    if(preset && std::string_view(preset.attribute("prst").value())!="rect") context.issue("picture-shape",context.part,"Nonrectangular picture shape");
    const auto offset=element(transform,"off",drawing);
    if(decimal(offset,"x") || decimal(offset,"y")) context.issue("picture-transform",context.part,"Nonzero picture shape offset");
    const auto embed=relationship(blip,"embed");
    if(embed.empty()) {context.issue("external-picture",context.part,"Picture has no embedded resource");return false;}
    const auto part=related(parts,context.part,"image",embed);if(part.empty()) throw std::invalid_argument("Missing embedded image relationship");
    const auto types=xml(parts.at("[Content_Types].xml"));std::string type;
    for(auto node:types.document_element().children()) if(std::string_view(node.attribute("Extension").value())==part.substr(part.rfind('.')+1)) type=node.attribute("ContentType").value();
    for(auto node:types.document_element().children()) if(std::string_view(node.attribute("PartName").value())=="/"+part) type=node.attribute("ContentType").value();
    if(type!="image/png" && type!="image/jpeg") throw std::invalid_argument("Invalid embedded image content type");
    const auto& bytes=parts.at(part);const bool jpeg=bytes.size()>=3 && bytes[0]==0xff && bytes[1]==0xd8 && bytes[2]==0xff;
    if(!jpeg && (bytes.size()<8 || bytes[0]!=137 || bytes[1]!=80 || bytes[2]!=78 || bytes[3]!=71)) throw std::invalid_argument("Embedded image is neither PNG nor JPEG");
    if(jpeg && part.ends_with(".png")) context.issue("image-signature",context.part,"JPEG bytes in a PNG-named resource; decoded by signature and exported losslessly",DocxIssueKind::information);
    const auto dimensions=element(inline_node,"extent",wp);FrameGeometry geometry;geometry.width=extent(dimensions,"cx");geometry.height=extent(dimensions,"cy");
    const auto pixels=jpeg ? jpeg_pixels(bytes) : png_pixels(bytes);context.check();
    if(pixels->pixels().size()>maximum_bytes-decoded_image_bytes) throw std::invalid_argument("DOCX decoded images exceed 64 MiB");
    decoded_image_bytes+=pixels->pixels().size();
    const auto anchor=id(),object=id();const auto properties=element(inline_node,"docPr",wp);
    state.bookmarks.push_back({anchor,"_TurjanImage"+std::to_string(object),{{at},{at}}});
    AnchoredObject image{object,AnchoredKind::image,anchor,body_story,geometry};image.inline_reference=true;image.image=pixels;
    image.title=properties.attribute("title").value();image.description=properties.attribute("descr").value();state.objects.push_back(std::move(image));
    return true;
}
// Emit standard DrawingML, using part-local relationship IDs and exact pixels.
// Widths are the canonical physical twips; pixels are never screen-size resampled.
void Writer::picture(Node run,const AnchoredObject& object) {
    auto& images=image_ids[context.part];const auto key="rIdImage"+std::to_string(object.id);images.emplace(object.id,key);
    auto root=run.root().first_child();if(!root.attribute("xmlns:wp")) {
        if(!root.attribute("xmlns:r")) root.append_attribute("xmlns:r")=relationships;
        root.append_attribute("xmlns:wp")=wp;root.append_attribute("xmlns:a")=drawing;root.append_attribute("xmlns:pic")=picture_uri;
    }
    auto inline_node=add(run,"drawing").append_child("wp:inline");
    auto dimensions=inline_node.append_child("wp:extent");dimensions.append_attribute("cx").set_value(std::int64_t(object.geometry.width)*635);dimensions.append_attribute("cy").set_value(std::int64_t(object.geometry.height)*635);
    auto properties=inline_node.append_child("wp:docPr");properties.append_attribute("id").set_value(object.id);properties.append_attribute("name")=("Image"+std::to_string(object.id)).c_str();
    if(!object.title.empty()) properties.append_attribute("title")=object.title.c_str();if(!object.description.empty()) properties.append_attribute("descr")=object.description.c_str();
    auto graphic=inline_node.append_child("a:graphic").append_child("a:graphicData");graphic.append_attribute("uri")=picture_uri;
    auto pic=graphic.append_child("pic:pic"),nonvisual=pic.append_child("pic:nvPicPr");
    auto identity=nonvisual.append_child("pic:cNvPr");identity.append_attribute("id").set_value(object.id);identity.append_attribute("name")="Image";nonvisual.append_child("pic:cNvPicPr");
    auto fill=pic.append_child("pic:blipFill"),blip=fill.append_child("a:blip");blip.append_attribute("r:embed")=key.c_str();fill.append_child("a:stretch").append_child("a:fillRect");
    auto shape=pic.append_child("pic:spPr"),transform=shape.append_child("a:xfrm");auto offset=transform.append_child("a:off");offset.append_attribute("x")=0;offset.append_attribute("y")=0;
    auto size=transform.append_child("a:ext");size.append_attribute("cx").set_value(std::int64_t(object.geometry.width)*635);size.append_attribute("cy").set_value(std::int64_t(object.geometry.height)*635);
    auto geometry=shape.append_child("a:prstGeom");geometry.append_attribute("prst")="rect";geometry.append_child("a:avLst");
}
// Write header text using the same paragraph/style/link conversion as the body.
void Writer::write_header(Package& parts) {
    const auto old=context.part;
    for(const auto& [owner,filename]:{std::pair{state->header,"header.xml"},std::pair{state->first_header,"firstHeader.xml"}}) {
        if(owner==body_story) continue;context.part="word/"+std::string(filename);pugi::xml_document document;
        auto root=document.append_child("w:hdr");root.append_attribute("xmlns:w")=word;drawing_namespaces(root);
        story(root,owner,state->page.width-state->page.margin_left-state->page.margin_right);parts[context.part]=xml_bytes(document);
        if(!hyperlink_ids[context.part].empty()) {
            pugi::xml_document rel;auto r=rel.append_child("Relationships");r.append_attribute("xmlns")=rels;
            for(const auto& [target,id]:hyperlink_ids[context.part]) {
                auto edge=r.append_child("Relationship");edge.append_attribute("Id")=id.c_str();edge.append_attribute("Type")=(std::string(relationships)+"/hyperlink").c_str();edge.append_attribute("Target")=target.c_str();edge.append_attribute("TargetMode")="External";
            }
            parts["word/_rels/"+std::string(filename)+".rels"]=xml_bytes(rel);
        }
    }
    context.part=old;
}
// Merge resources into each existing relationships part. Pixel equality survives
// repeated saves; source ZIP names and compressed PNG bytes need not be identical.
void Writer::write_images(Package& parts) {
    std::set<ObjectId> encoded;
    for(const auto& [part,images]:image_ids) {
        if(images.empty()) continue;
        const auto slash=part.rfind('/');const auto name=part.substr(0,slash+1)+"_rels/"+part.substr(slash+1)+".rels";
        pugi::xml_document rel;if(parts.contains(name)) rel=xml(parts.at(name));
        auto root=rel.document_element();if(!root) {root=rel.append_child("Relationships");root.append_attribute("xmlns")=rels;}
        for(const auto& [object,id]:images) {
            const auto filename="image"+std::to_string(object)+".png";
            auto edge=root.append_child("Relationship");edge.append_attribute("Id")=id.c_str();edge.append_attribute("Type")=(std::string(relationships)+"/image").c_str();edge.append_attribute("Target")=("media/"+filename).c_str();
            if(encoded.insert(object).second) {
                context.check();const auto& pixels=*find_object(*state,object).image;std::vector<unsigned char> png;
                if(lodepng::encode(png,pixels.pixels().data(),pixels.width(),pixels.height())) throw std::runtime_error("PNG encoding failed");
                parts["word/media/"+filename]=std::move(png);
            }
        }
        parts[name]=xml_bytes(rel);
    }
}
}
