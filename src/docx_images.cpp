// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include "lodepng.h"
#include <algorithm>
#include <charconv>
#include <limits>
#include <tuple>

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
Twips coordinate(Node node) {
    const std::string_view text=node.text().as_string();std::int64_t value=0;
    const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value);
    if(parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size() || value<-std::int64_t(10000000)*635 || value>std::int64_t(10000000)*635) throw std::invalid_argument("Invalid drawing offset");
    return static_cast<Twips>((value+(value>=0 ? 317 : -317))/635);
}
Twips extent(Node node,const char* name) {
    const auto value=decimal(node,name);
    if(value<635 || value>std::int64_t(10000000)*635) throw std::invalid_argument("Invalid image physical extent");
    return static_cast<Twips>((value+317)/635);
}
// Distances share the bounded physical coordinate range before narrowing.
Twips distance(Node node,const char* name) {
    const auto value=decimal(node,name);
    if(value<0 || value>std::int64_t(10000000)*635) throw std::invalid_argument("Invalid picture wrapping distance");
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

}
// A DrawingML inline picture owns one source atom and immutable decoded pixels.
// Non-identity transforms/crops/effects are reported instead of silently dropped.
bool Reader::picture(Node source,Position at) {
    auto inline_node=element(source,"inline",wp);const bool anchored=!inline_node;
    if(anchored) inline_node=element(source,"anchor",wp);
    if(!inline_node) {context.issue("floating-picture",context.part,"Unknown drawing placement");return false;}
    FrameGeometry placement;
    if(anchored) {
        const auto h=element(inline_node,"positionH",wp),v=element(inline_node,"positionV",wp);
        if(std::string_view(h.attribute("relativeFrom").value())!="column" || std::string_view(v.attribute("relativeFrom").value())!="paragraph" || (!element(inline_node,"wrapNone",wp) && !element(inline_node,"wrapSquare",wp))) {
            context.issue("floating-picture",context.part,"Only paragraph-relative none/square picture wrapping is supported");return false;
        }
        if(auto square=element(inline_node,"wrapSquare",wp)) {
            if(std::string_view(square.attribute("wrapText").value())!="largest") {context.issue("picture-wrap-side",context.part,"Unsupported square wrap side");return false;}
            placement.wrap=Wrap::square;
            placement.wrap_left=distance(inline_node,"distL");
            placement.wrap_right=distance(inline_node,"distR");
            placement.wrap_top=distance(inline_node,"distT");
            placement.wrap_bottom=distance(inline_node,"distB");
        }
        placement.x=coordinate(element(h,"posOffset",wp));
        placement.y=coordinate(element(v,"posOffset",wp));
        const auto z=decimal(inline_node,"relativeHeight");if(z<0 || z>2147483647) throw std::invalid_argument("Invalid image stacking order");placement.z_order=static_cast<std::int32_t>(z);
    }
    const auto graphic=element(inline_node,"graphic",drawing),data=element(graphic,"graphicData",drawing);
    const auto pic=element(data,"pic",picture_uri),fill=element(pic,"blipFill",picture_uri),blip=element(fill,"blip",drawing);
    if(!pic || !blip || std::string_view(data.attribute("uri").value())!=picture_uri) {context.issue("drawing-kind",context.part,"Non-picture DrawingML");return false;}
    const auto shape=element(pic,"spPr",picture_uri),transform=element(shape,"xfrm",drawing);
    const auto rotation=decimal(transform,"rot"),flip_h=decimal(transform,"flipH"),flip_v=decimal(transform,"flipV");
    if(rotation<-21600000 || rotation>21600000) throw std::invalid_argument("Invalid image rotation");
    if(placement.wrap==Wrap::square && rotation) {context.issue("picture-wrap-rotation",context.part,"Rotated square-wrapping pictures require a later profile");return false;}
    const bool identity=(rotation==0 && !flip_h && !flip_v) || (rotation==10800000 && flip_h==1 && flip_v==1);
    bool cropped=false;
    if(auto crop=element(fill,"srcRect",drawing)) {
        for(auto a:crop.attributes()) if(std::string_view(a.name())!="l" && std::string_view(a.name())!="r" && std::string_view(a.name())!="t" && std::string_view(a.name())!="b") cropped=true;
        for(const auto* edge:{"l","r","t","b"}) cropped|=decimal(crop,edge)!=0;
        cropped|=bool(crop.first_child());
    }
    if((!identity && !anchored) || (anchored && (flip_h || flip_v)) || cropped || element(shape,"effectLst",drawing) || element(shape,"effectDag",drawing)) {
        context.issue("picture-transform",context.part,"Picture crop, rotation or effects");return false;
    }
    for(auto node:blip.children()) if(local(node.name())!="extLst") context.issue("picture-effect",context.part,"Unsupported blip effect");
    for(auto node:shape.children()) if(local(node.name())!="xfrm" && local(node.name())!="prstGeom" && local(node.name())!="noFill" && !(local(node.name())=="ln" && element(node,"noFill",drawing))) context.issue("picture-effect",context.part,"Unsupported picture shape property");
    const auto preset=element(shape,"prstGeom",drawing);
    if(preset && std::string_view(preset.attribute("prst").value())!="rect") context.issue("picture-shape",context.part,"Nonrectangular picture shape");
    const auto offset=element(transform,"off",drawing);
    if(decimal(offset,"x") || decimal(offset,"y")) context.issue("picture-transform",context.part,"Nonzero picture shape offset");
    const auto embed=relationship(blip,"embed"),link=relationship(blip,"link");
    if(embed.empty() && link.empty()) throw std::invalid_argument("Picture lacks image relationship");
    if(!embed.empty() && !link.empty()) {context.issue("external-picture-cache",context.part,"Linked image with embedded cache requires a later profile");return false;}
    std::shared_ptr<const ImageData> pixels;std::string target;
    if(!link.empty()) {
        target=external_relationship(parts,context.part,link,"image");
        context.issue("linked-picture-placeholder",context.part,"External image link retained without network access; offline placeholder displayed",DocxIssueKind::information);
    } else {
        const auto part=related(parts,context.part,"image",embed);if(part.empty()) throw std::invalid_argument("Missing embedded image relationship");
        const auto types=xml(parts.at("[Content_Types].xml"));std::string type;
        for(auto node:types.document_element().children()) if(std::string_view(node.attribute("Extension").value())==part.substr(part.rfind('.')+1)) type=node.attribute("ContentType").value();
        for(auto node:types.document_element().children()) if(std::string_view(node.attribute("PartName").value())=="/"+part) type=node.attribute("ContentType").value();
        if(type!="image/png" && type!="image/jpeg" && type!="application/octet-stream") throw std::invalid_argument("Invalid embedded image content type");
        const auto& bytes=parts.at(part);const bool jpeg=bytes.size()>=3 && bytes[0]==0xff && bytes[1]==0xd8 && bytes[2]==0xff;
        if(!jpeg && (bytes.size()<8 || bytes[0]!=137 || bytes[1]!=80 || bytes[2]!=78 || bytes[3]!=71)) throw std::invalid_argument("Embedded image is neither PNG nor JPEG");
        if(type=="application/octet-stream") context.issue("image-content-type",context.part,"Generic binary image resource decoded by validated PNG/JPEG signature",DocxIssueKind::information);
        if(jpeg && part.ends_with(".png")) context.issue("image-signature",context.part,"JPEG bytes in a PNG-named resource; decoded by signature and exported losslessly",DocxIssueKind::information);
        if(auto cached=decoded_images.find(part);cached!=decoded_images.end()) pixels=cached->second;
        else {
            pixels=jpeg ? jpeg_pixels(bytes) : png_pixels(bytes);
            if(pixels->pixels().size()>maximum_bytes-decoded_image_bytes) throw std::invalid_argument("DOCX decoded images exceed 64 MiB");
            decoded_image_bytes+=pixels->pixels().size();decoded_images.emplace(part,pixels);
        }
    }
    const auto dimensions=element(inline_node,"extent",wp);FrameGeometry geometry=placement;geometry.rotation=anchored ? static_cast<std::int32_t>(rotation) : 0;geometry.width=extent(dimensions,"cx");geometry.height=extent(dimensions,"cy");
    context.check();
    const auto anchor=id(),object=id();const auto properties=element(inline_node,"docPr",wp);
    state.bookmarks.push_back({anchor,"_TurjanImage"+std::to_string(object),{{at},{at}}});
    AnchoredObject image{object,AnchoredKind::image,anchor,body_story,geometry};image.inline_reference=!anchored;image.image=pixels;image.external_image=std::move(target);
    image.title=properties.attribute("title").value();image.description=properties.attribute("descr").value();state.objects.push_back(std::move(image));
    return true;
}
// Emit standard DrawingML, using part-local relationship IDs and exact pixels.
// Widths are the canonical physical twips; pixels are never screen-size resampled.
void Writer::picture(Node run,const AnchoredObject& object) {
    auto& images=image_ids[context.part];const auto key="rIdImage"+std::to_string(object.id);images.emplace(object.id,key);
    auto root=run.root().first_child();
    if(!root.attribute("xmlns:r")) root.append_attribute("xmlns:r")=relationships;
    if(!root.attribute("xmlns:wp")) root.append_attribute("xmlns:wp")=wp;
    if(!root.attribute("xmlns:a")) root.append_attribute("xmlns:a")=drawing;
    if(!root.attribute("xmlns:pic")) root.append_attribute("xmlns:pic")=picture_uri;
    auto inline_node=add(run,"drawing").append_child(object.inline_reference ? "wp:inline" : "wp:anchor");
    if(!object.inline_reference) {
        inline_node.append_attribute("relativeHeight")=object.geometry.z_order;
        for(const auto* name:{"simplePos","behindDoc","locked"}) inline_node.append_attribute(name)=0;
        inline_node.append_attribute("layoutInCell")=1;inline_node.append_attribute("allowOverlap")=1;
        auto simple=inline_node.append_child("wp:simplePos");simple.append_attribute("x")=0;simple.append_attribute("y")=0;
        for(const auto& [name,relative,offset]:{std::tuple{"wp:positionH","column",object.geometry.x},std::tuple{"wp:positionV","paragraph",object.geometry.y}}) {
            auto position=inline_node.append_child(name);position.append_attribute("relativeFrom")=relative;position.append_child("wp:posOffset").text().set(std::int64_t(offset)*635);
        }
    }
    auto dimensions=inline_node.append_child("wp:extent");dimensions.append_attribute("cx").set_value(std::int64_t(object.geometry.width)*635);dimensions.append_attribute("cy").set_value(std::int64_t(object.geometry.height)*635);
    if(!object.inline_reference) {
        if(object.geometry.wrap==Wrap::square) {
            inline_node.append_child("wp:wrapSquare").append_attribute("wrapText")="largest";
            for(const auto& [name,value]:{std::pair{"distL",object.geometry.wrap_left},std::pair{"distT",object.geometry.wrap_top},std::pair{"distR",object.geometry.wrap_right},std::pair{"distB",object.geometry.wrap_bottom}})
                inline_node.append_attribute(name).set_value(std::int64_t(value)*635);
        } else inline_node.append_child("wp:wrapNone");
    }
    auto properties=inline_node.append_child("wp:docPr");properties.append_attribute("id").set_value(object.id);properties.append_attribute("name")=("Image"+std::to_string(object.id)).c_str();
    if(!object.title.empty()) properties.append_attribute("title")=object.title.c_str();if(!object.description.empty()) properties.append_attribute("descr")=object.description.c_str();
    auto graphic=inline_node.append_child("a:graphic").append_child("a:graphicData");graphic.append_attribute("uri")=picture_uri;
    auto pic=graphic.append_child("pic:pic"),nonvisual=pic.append_child("pic:nvPicPr");
    auto identity=nonvisual.append_child("pic:cNvPr");identity.append_attribute("id").set_value(object.id);identity.append_attribute("name")="Image";nonvisual.append_child("pic:cNvPicPr");
    auto fill=pic.append_child("pic:blipFill"),blip=fill.append_child("a:blip");blip.append_attribute(object.external_image.empty() ? "r:embed" : "r:link")=key.c_str();fill.append_child("a:stretch").append_child("a:fillRect");
    auto shape=pic.append_child("pic:spPr"),transform=shape.append_child("a:xfrm");if(object.geometry.rotation) transform.append_attribute("rot")=object.geometry.rotation;auto offset=transform.append_child("a:off");offset.append_attribute("x")=0;offset.append_attribute("y")=0;
    auto size=transform.append_child("a:ext");size.append_attribute("cx").set_value(std::int64_t(object.geometry.width)*635);size.append_attribute("cy").set_value(std::int64_t(object.geometry.height)*635);
    auto geometry=shape.append_child("a:prstGeom");geometry.append_attribute("prst")="rect";geometry.append_child("a:avLst");
}
// Merge resources into each existing relationships part. Pixel equality survives
// repeated saves; source ZIP names and compressed PNG bytes need not be identical.
void Writer::write_images(Package& parts) {
    std::map<const ImageData*,std::string> encoded;
    for(const auto& [part,images]:image_ids) {
        if(images.empty()) continue;
        const auto slash=part.rfind('/');const auto name=part.substr(0,slash+1)+"_rels/"+part.substr(slash+1)+".rels";
        pugi::xml_document rel;if(parts.contains(name)) rel=xml(parts.at(name));
        auto root=rel.document_element();if(!root) {root=rel.append_child("Relationships");root.append_attribute("xmlns")=rels;}
        for(const auto& [object,id]:images) {
            const auto& source=find_object(*state,object);
            if(!source.external_image.empty()) {
                auto edge=root.append_child("Relationship");edge.append_attribute("Id")=id.c_str();edge.append_attribute("Type")=(std::string(relationships)+"/image").c_str();edge.append_attribute("TargetMode")="External";edge.append_attribute("Target")=source.external_image.c_str();continue;
            }
            const auto [resource,fresh]=encoded.try_emplace(source.image.get(),"image"+std::to_string(object)+".png");
            const auto& filename=resource->second;
            auto edge=root.append_child("Relationship");edge.append_attribute("Id")=id.c_str();edge.append_attribute("Type")=(std::string(relationships)+"/image").c_str();edge.append_attribute("Target")=("media/"+filename).c_str();
            if(fresh) {
                context.check();const auto& pixels=*find_object(*state,object).image;std::vector<unsigned char> png;
                if(lodepng::encode(png,pixels.pixels().data(),pixels.width(),pixels.height())) throw std::runtime_error("PNG encoding failed");
                parts["word/media/"+filename]=std::move(png);
            }
        }
        parts[name]=xml_bytes(rel);
    }
}
}
