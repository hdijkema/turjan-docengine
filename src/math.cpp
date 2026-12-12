// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/document.h"
#include <functional>
#include <algorithm>
namespace turjan {
// Reject malformed or hostile expressions before they enter immutable history.
void validate_math(const MathNode& root) {
    std::size_t count=0,bytes=0;
    std::function<void(const MathNode&,unsigned)> visit=[&](const auto& node,unsigned depth) {
        if(++count>512 || depth>16 || (bytes+=node.text.size())>4096) throw std::invalid_argument("Math expression exceeds bounded profile");
        grapheme_boundaries(node.text);const auto n=node.children.size();
        if(node.kind==MathKind::text) {
            if(n || node.text.empty()) throw std::invalid_argument("Invalid math text");
        } else {
            if(!node.text.empty() || node.normal) throw std::invalid_argument("Structural math node carries text formatting");
            if((node.kind==MathKind::radical || node.kind==MathKind::delimiter || node.kind==MathKind::display_equation) && n!=1) throw std::invalid_argument("Math operand missing");
            if((node.kind==MathKind::function || node.kind==MathKind::fraction || node.kind==MathKind::superscript || node.kind==MathKind::subscript || node.kind==MathKind::indexed_root) && n!=2)
                throw std::invalid_argument("Math structure requires two operands");
            if(node.kind==MathKind::display_equation && depth) throw std::invalid_argument("Display equation must be the root node");
            if(node.kind==MathKind::equation_array && (!n || n>32)) throw std::invalid_argument("Math array requires 1..32 rows");
            if(static_cast<unsigned>(node.kind)>static_cast<unsigned>(MathKind::display_equation)) throw std::invalid_argument("Unknown math node kind");
        }
        for(const auto& child:node.children) visit(child,depth+1);
    };visit(root,0);
}
// Copy semantics once; snapshots share const nodes, never caller-owned mutable data.
ObjectId Edit::insert_math(Position at,MathNode expression) {
    validate_math(expression);insert(at,std::string(note_reference_character));
    std::string name="_TurjanMath"+std::to_string(next_id_);
    while(std::any_of(draft_.bookmarks.begin(),draft_.bookmarks.end(),[&](const auto& b) {return b.name==name;})) name+='_';
    const auto anchor=add_bookmark(std::move(name),{{at},{at}});
    const auto object=allocate_id();AnchoredObject value{object,AnchoredKind::math,anchor};
    value.inline_reference=true;value.math=std::make_shared<const MathNode>(std::move(expression));draft_.objects.push_back(std::move(value));changed_=true;return object;
}
// Whole-expression replacement preserves source location, field/frame identities.
void Edit::set_math(ObjectId id,MathNode expression) {
    validate_math(expression);
    for(auto& object:draft_.objects) if(object.id==id) {
        if(object.kind!=AnchoredKind::math || !object.math) throw std::invalid_argument("Object is not managed math");
        if(*object.math==expression) return;
        object.math=std::make_shared<const MathNode>(std::move(expression));changed_=true;return;
    }
    throw std::out_of_range("Unknown math object");
}
}
