// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include "turjan/notes.h"
namespace turjan::docx {
namespace {
const char* formats[]{"decimal","lowerRoman","upperRoman"};
const char* restarts[]{"continuous","eachSect","eachPage"};
}
// Resolve document defaults, then the current single section's overrides. Only
// the bounded canonical policy is admitted; unsupported values remain reported.
void Reader::note_properties(Node parent,std::string_view part) {
    bool foot=false,end=false;
    for(auto group:parent.children()) {
        const bool endnote=is_word(group,"endnotePr");
        if(!endnote && !is_word(group,"footnotePr")) continue;
        auto& seen=endnote ? end : foot;
        if(seen) throw std::invalid_argument("Duplicate DOCX note policy");
        seen=true;
        auto candidate=state.notes;
        for(auto a:group.attributes()) if(std::string_view(a.name())!="xmlns" && !std::string_view(a.name()).starts_with("xmlns:")) context.issue("note-property",std::string(part),a.name());
        auto& policy=endnote ? candidate.endnotes : candidate.footnotes;
        std::set<std::string> properties;
        for(auto node:group.children()) {
            if(!is_word(node,local(node.name()))) continue;
            const auto key=local(node.name());
            if(key=="footnote" || key=="endnote") continue; // Unused separator-template references; note-part admission is separate.
            if(key!="numFmt" && key!="numStart" && key!="numRestart" && key!="pos") continue;
            if(!properties.insert(key).second) throw std::invalid_argument("Duplicate DOCX note property");
            const auto v=attr(node,"val");
            if(v.empty()) throw std::invalid_argument("DOCX note property requires a namespaced value");
            unsigned values=0;
            for(auto a:node.attributes()) {
                if(std::string_view(a.name())=="xmlns" || std::string_view(a.name()).starts_with("xmlns:")) continue;
                if(local(a.name())=="val" && (uri(node,a.name(),true)==word || uri(node,a.name(),true)==strict_word) && ++values>1)
                    throw std::invalid_argument("Duplicate DOCX note value");
                if(local(a.name())!="val" || (uri(node,a.name(),true)!=word && uri(node,a.name(),true)!=strict_word))
                    context.issue("note-property",std::string(part),a.name());
            }
            known(node,"",context,part);
            if(key=="numFmt") {
                if(v=="decimal") policy.format=NoteNumberFormat::decimal;
                else if(v=="lowerRoman") policy.format=NoteNumberFormat::lower_roman;
                else if(v=="upperRoman") policy.format=NoteNumberFormat::upper_roman;
                else context.issue("note-format",std::string(part),v);
            } else if(key=="numStart") {
                const auto n=number(v);
                if(n<0 || n>65535) throw std::invalid_argument("DOCX note start is outside unsignedShort range");
                if(!n) context.issue("note-start",std::string(part),"Zero note starts are outside the current profile");
                else policy.start=static_cast<std::uint32_t>(n);
            } else if(key=="numRestart") {
                if(v=="continuous") policy.restart=NoteRestart::continuous;
                else if(v=="eachSect") policy.restart=NoteRestart::each_section;
                else if(v=="eachPage" && !endnote) policy.restart=NoteRestart::each_page;
                else context.issue("note-restart",std::string(part),v);
            } else if(endnote) {
                if(v=="sectEnd") candidate.endnote_placement=EndnotePlacement::section_end;
                else if(v=="docEnd") candidate.endnote_placement=EndnotePlacement::document_end;
                else context.issue("note-position",std::string(part),v);
            } else {
                if(v=="pageBottom") candidate.footnote_placement=FootnotePlacement::page_bottom;
                else if(v=="beneathText") candidate.footnote_placement=FootnotePlacement::beneath_text;
                else if(v=="sectEnd") {candidate.footnote_placement=FootnotePlacement::beneath_text;context.issue("note-position-alias",std::string(part),"Word maps footnote sectEnd to beneathText",DocxIssueKind::information);}
                else context.issue("note-position",std::string(part),v);
            }
        }
        known(group,"numFmt numStart numRestart pos footnote endnote",context,part);
        validate_note_settings(candidate);state.notes=candidate;
    }
}
// Emit effective nondefault policy before compatibility settings. Ordinary
// packages keep their former bytes; used note parts/markers remain unsupported.
void Writer::note_properties(Node settings) {
    const NoteSettings defaults;
    auto group=[&](bool endnote) {
        const auto& policy=endnote ? state->notes.endnotes : state->notes.footnotes;
        const auto& base=endnote ? defaults.endnotes : defaults.footnotes;
        const bool placement=endnote ? state->notes.endnote_placement!=defaults.endnote_placement : state->notes.footnote_placement!=defaults.footnote_placement;
        if(policy==base && !placement) return;
        auto node=add(settings,endnote ? "endnotePr" : "footnotePr");
        if(placement) value(node,"pos",endnote ? "docEnd" : "beneathText");
        if(policy.format!=base.format) value(node,"numFmt",formats[static_cast<unsigned>(policy.format)]);
        if(policy.start!=1) value(node,"numStart",policy.start);
        if(policy.restart!=NoteRestart::continuous) {
            if(endnote && policy.restart==NoteRestart::each_page) context.issue("note-restart","word/settings.xml","Endnote each-page restart requires Word qualification");
            else value(node,"numRestart",restarts[static_cast<unsigned>(policy.restart)]);
        }
    };
    group(false);group(true);
}
}
