// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <functional>
#include <algorithm>
namespace turjan::docx {
namespace {
constexpr const char* ns="http://schemas.openxmlformats.org/officeDocument/2006/math";
Node part(Node node,std::string_view name) {
    for(auto child:node.children()) if(local(child.name())==name && uri(child,child.name())==ns) return child;
    return {};
}
std::string value(Node node,const char* name="val") {
    for(auto attribute:node.attributes()) if(local(attribute.name())==name && uri(node,attribute.name(),true)==ns) return attribute.value();
    return {};
}
Node add_math(Node node,const char* name) {return node.append_child(("m:"+std::string(name)).c_str());}
}
// Convert a bounded semantic subset, never retain arbitrary source XML. Unknown
// structures/properties remain explicit unsupported features rather than text.
void Reader::math(Node source,Position at,CharacterStyle& format) {
    std::optional<CharacterStyle> resolved;
    std::size_t count=0;
    std::function<MathNode(Node,unsigned)> read=[&](Node node,unsigned depth)->MathNode {
        if(++count>512 || depth>16) throw std::invalid_argument("OMML expression exceeds bounded profile");
        MathNode result;
        if(uri(node,node.name())!=ns) throw std::invalid_argument("Foreign math element");
        const auto name=local(node.name());
        if(name=="rad" || name=="d" || name=="func" || name=="f" || name=="sSup" || name=="sSub" || name=="eqArr" || name=="oMathPara") {
            const auto allowed=name=="rad" ? "radPr deg e" : name=="d" ? "dPr e" : name=="func" ? "funcPr fName e" : name=="f" ? "fPr num den" : name=="sSup" ? "sSupPr e sup" : name=="sSub" ? "sSubPr e sub" : name=="eqArr" ? "eqArrPr e" : "oMath";
            for(auto child:node.children()) {
                if(child.type()!=pugi::node_element) continue;
                const auto key=local(child.name());
                const bool accepted=(" "+std::string(allowed)+" ").find(" "+key+" ")!=std::string::npos;
                if(uri(child,child.name())!=ns || !accepted) context.issue("math-structure-property",context.part,"Unsupported mathematical structural child");
                if(key=="funcPr" || key=="fPr" || key=="sSupPr" || key=="sSubPr" || key=="eqArrPr") for(auto property:child.children()) if(local(property.name())!="ctrlPr" || uri(property,property.name())!=ns) context.issue("math-structure-property",context.part,"Unsupported mathematical layout property");
                if(!(name=="eqArr" && key=="e") && std::count_if(node.children().begin(),node.children().end(),[&](Node other) {return local(other.name())==key;})!=1) throw std::invalid_argument("Duplicate mathematical operand");
            }
        }
        if(name=="r") {
            result.kind=MathKind::text;const auto properties=part(node,"rPr"),style=part(properties,"sty");
            if(style && value(style)!="p" && value(style)!="i") context.issue("math-run-style",context.part,"Bold mathematical style requires a later profile");
            result.normal=style && value(style)=="p";
            for(auto p:properties.children()) if(p!=style) context.issue("math-run-property",context.part,"Unsupported mathematical run property");
            for(auto n:node.children()) {
                if(n.type()!=pugi::node_element) continue;
                if(n==properties) continue;
                if(is_word(n,"rPr")) {
                    const auto applied=run_format(n,format);
                    if(resolved && *resolved!=applied) context.issue("math-run-format",context.part,"Mixed mathematical run formats require a later profile");
                    if(!resolved) resolved=applied;
                } else if(n==part(node,"t")) result.text+=n.text().as_string();
                else context.issue("math-run-content",context.part,"Unsupported mathematical run child");
            }
        } else if(name=="rad") {
            result.kind=MathKind::radical;const auto properties=part(node,"radPr"),degree=part(node,"deg");
            const auto hidden=value(part(properties,"degHide"));
            if(!hidden.empty() && hidden!="0" && hidden!="1") throw std::invalid_argument("Invalid radical degree visibility");
            if(hidden=="1" && degree.first_child()) context.issue("math-root-degree",context.part,"Hidden nonempty radical degree");
            for(auto p:properties.children()) if(local(p.name())!="degHide" && local(p.name())!="ctrlPr") context.issue("math-radical-property",context.part,"Unsupported radical property");
            if(hidden!="1" && degree.first_child()) {result.kind=MathKind::indexed_root;result.children.push_back(read(degree,depth+1));}
            result.children.push_back(read(part(node,"e"),depth+1));
        } else if(name=="d") {
            result.kind=MathKind::delimiter;const auto properties=part(node,"dPr");
            for(auto p:properties.children()) if(local(p.name())!="ctrlPr") context.issue("math-delimiter-property",context.part,"Only default round delimiters are supported");
            result.children.push_back(read(part(node,"e"),depth+1));
        } else if(name=="func") {
            result.kind=MathKind::function;
            result.children.push_back(read(part(node,"fName"),depth+1));result.children.push_back(read(part(node,"e"),depth+1));
        } else if(name=="f" || name=="sSup" || name=="sSub") {
            result.kind=name=="f" ? MathKind::fraction : name=="sSup" ? MathKind::superscript : MathKind::subscript;
            result.children.push_back(read(part(node,name=="f" ? "num" : "e"),depth+1));
            result.children.push_back(read(part(node,name=="f" ? "den" : name=="sSup" ? "sup" : "sub"),depth+1));
        } else if(name=="eqArr") {
            result.kind=MathKind::equation_array;
            for(auto n:node.children()) if(n.type()!=pugi::node_element || n==part(node,"eqArrPr")) continue;else result.children.push_back(read(n,depth+1));
        } else if(name=="oMathPara") {
            result.kind=MathKind::display_equation;result.children.push_back(read(part(node,"oMath"),depth+1));
        } else if(name=="oMath" || name=="e" || name=="fName" || name=="num" || name=="den" || name=="sup" || name=="sub" || name=="deg") {
            for(auto n:node.children()) if(n.type()==pugi::node_element) result.children.push_back(read(n,depth+1));
        } else {context.issue("math-structure",context.part,"Unsupported mathematical structure");throw DocxUnsupported(context.issues);}
        return result;
    };
    auto expression=read(source,0);validate_math(expression);if(resolved) format=*resolved;const auto anchor=id(),object=id();
    state.bookmarks.push_back({anchor,"_TurjanMath"+std::to_string(object),{{at},{at}}});
    AnchoredObject math{object,AnchoredKind::math,anchor};math.inline_reference=true;math.math=std::make_shared<const MathNode>(std::move(expression));state.objects.push_back(std::move(math));
}
// Reconstruct standard OMML from owned semantics, preserving radicals, grouping
// and function names through every save rather than emitting display Unicode.
void Writer::math(Node parent,const AnchoredObject& object,const CharacterStyle& format) {
    auto root=parent;while(root.parent().type()!=pugi::node_document) root=root.parent();
    if(!root.attribute("xmlns:m")) root.append_attribute("xmlns:m")=ns;
    std::function<void(Node,const MathNode&)> write=[&](Node parent,const MathNode& node) {
        if(node.kind==MathKind::sequence) {for(const auto& child:node.children) write(parent,child);return;}
        if(node.kind==MathKind::display_equation) {write(parent,node.children.front());return;}
        const auto name=node.kind==MathKind::text ? "r" : node.kind==MathKind::radical || node.kind==MathKind::indexed_root ? "rad" : node.kind==MathKind::delimiter ? "d" : node.kind==MathKind::fraction ? "f" : node.kind==MathKind::superscript ? "sSup" : node.kind==MathKind::subscript ? "sSub" : node.kind==MathKind::equation_array ? "eqArr" : "func";
        auto target=add_math(parent,name);
        if(node.kind==MathKind::text) {
            if(node.normal) add_math(add_math(target,"rPr"),"sty").append_attribute("m:val")="p";
            auto appearance=format;appearance.family="Cambria Math";appearance.bold=false;appearance.italic=false;
            write_character(add(target,"rPr"),character_patch(appearance),CharacterStyle{},false,context);
            add_math(target,"t").text().set(node.text.c_str());
        } else if(node.kind==MathKind::radical) {
            add_math(add_math(target,"radPr"),"degHide").append_attribute("m:val")="1";add_math(target,"deg");write(add_math(target,"e"),node.children.front());
        } else if(node.kind==MathKind::indexed_root) {write(add_math(target,"deg"),node.children[0]);write(add_math(target,"e"),node.children[1]);}
        else if(node.kind==MathKind::delimiter) write(add_math(target,"e"),node.children.front());
        else if(node.kind==MathKind::equation_array) {for(const auto& row:node.children) write(add_math(target,"e"),row);}
        else if(node.kind==MathKind::fraction || node.kind==MathKind::superscript || node.kind==MathKind::subscript) {
            write(add_math(target,node.kind==MathKind::fraction ? "num" : "e"),node.children[0]);
            write(add_math(target,node.kind==MathKind::fraction ? "den" : node.kind==MathKind::superscript ? "sup" : "sub"),node.children[1]);
        } else {write(add_math(target,"fName"),node.children[0]);write(add_math(target,"e"),node.children[1]);}
    };
    if(object.math->kind==MathKind::display_equation) parent=add_math(parent,"oMathPara");
    write(add_math(parent,"oMath"),*object.math);
}
}
