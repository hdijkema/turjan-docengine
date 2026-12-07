// SPDX-License-Identifier: LGPL-3.0-or-later
#include <turjan/fields.h>
#include <turjan/text_editor.h>

// Compile/link through the installed package only, exercising transitive Unicode
// linkage and the SDK character structures rather than build-tree aliases.
int main() {
    auto document = std::make_shared<turjan::Document>();
    document->edit("Consumer", [](turjan::Edit& edit) { edit.insert({1, 0}, "Installed component"); });
    if (document->snapshot()->paragraphs[0]->text != "Installed component") return 1;
    turjan::ObjectId frame=0; turjan::BookmarkId anchor=0;
    document->edit("Installed placement",[&](turjan::Edit& edit) {
        anchor=edit.add_bookmark("placement",{{{1,0}},{{1,0}}}); frame=edit.add_anchored_object(turjan::AnchoredKind::text_box,anchor);
        edit.set_object_placement(frame,anchor,{120,240,2400,1200,turjan::Wrap::square,2});
    });
    if(turjan::find_object(*document->snapshot(),frame).geometry.x!=120) return 21;

    auto range = document->track({{{1, 0}}, {{1, 9}}});
    document->edit("Style", [](turjan::Edit& edit) {
        turjan::ParagraphStyle style;
        style.character.bold = true;
        style.character.scale_percent = 95;
        style.character.tracking = -12;
        style.character.baseline_raise = 40;
        style.character.kerning = turjan::KerningMode::threshold;
        style.character.kerning_minimum = 240;
        style.layout.keep_with_next=true; style.layout.keep_lines=true; style.layout.widow_control=true;
        style.layout.line_spacing={turjan::LineSpacingRule::exact,290};
        style.character_origin = turjan::StyleOrigin::direct;
        edit.set_style(1, style);
    });
    if (!document->snapshot()->paragraphs[0]->style.character.bold) return 4;
    const auto& typography=document->snapshot()->paragraphs[0]->style.character;
    if (typography.scale_percent!=95 || typography.tracking!= -12 || typography.baseline_raise!=40 ||
        typography.kerning!=turjan::KerningMode::threshold || typography.kerning_minimum!=240) return 9;
    if(document->snapshot()->paragraphs[0]->style.layout.line_spacing!=turjan::LineSpacing{turjan::LineSpacingRule::exact,290}) return 10;
    if (turjan::grapheme_boundaries("abc").size() != 4) return 5;
    if (range.value().last.position.byte_offset != 9) return 6;
    turjan::FieldId reference = 0;
    document->edit("Reference", [&](turjan::Edit& edit) {
        const auto target = edit.add_bookmark("consumer", {{{1, 0}}, {{1, 9}}});
        reference = edit.add_field(turjan::FieldKind::bookmark_text, {{1, 0}}, target);
    });
    if (turjan::evaluate_field(*document->snapshot(), reference).text != "Installed") return 7;
    document->edit("Installed topology", [](turjan::Edit& edit) {
        const auto table = edit.insert_table(turjan::body_story, 1, 1, 2);
        const auto cell = turjan::find_table(edit.state(), table).cells.front();
        const auto paragraph = turjan::find_story(edit.state(), cell).blocks.front().id;
        edit.insert({paragraph, 0}, "Installed cell");
    });
    turjan::validate_structure(*document->snapshot());
    if (document->snapshot()->tables.size() != 1) return 8;
    const auto table_id=document->snapshot()->tables.front().id;
    turjan::TextEditor editor(document);
    const auto installed_table=turjan::find_table(*document->snapshot(),table_id);
    if(turjan::table_cell_at(installed_table,0,1)!=installed_table.cells.back() ||
       turjan::table_cell_address(installed_table,installed_table.cells.back())!=turjan::TableCellAddress{0,1}) return 17;
    editor.select_cells(table_id,installed_table.cells.front(),installed_table.cells.back());
    if(!editor.table_selection() || editor.table_selection()->columns!=2 || editor.selected_text()!="Installed cell\t") return 16;
    editor.clear_table_selection();
    document->edit("Installed table properties",[&](turjan::Edit& edit) { turjan::TableProperties p; p.title="Installed metadata"; edit.set_table_properties(table_id,p); });
    if(turjan::find_table(*document->snapshot(),table_id).properties.title!="Installed metadata") return 15;
    document->edit("Installed widths",[&](turjan::Edit& edit) { edit.set_table_column_widths(table_id,{1440,4320}); });
    if(turjan::find_table(*document->snapshot(),table_id).column_widths!=std::vector<turjan::Twips>{1440,4320}) return 14;
    document->edit("Installed merge",[&](turjan::Edit& edit) { edit.merge_table_cells(table_id,{0,0,1,2}); });
    if(turjan::find_table(*document->snapshot(),table_id).cells.size()!=1) return 18;
    document->edit("Installed split",[&](turjan::Edit& edit) { edit.split_table_cell(table_id,installed_table.cells.front(),1,2); });
    if(turjan::find_table(*document->snapshot(),table_id).cells.size()!=2) return 19;
    document->edit("Installed band removal",[&](turjan::Edit& edit) {
        edit.remove_table_column(table_id,1);
    });
    if(turjan::find_table(*document->snapshot(),table_id).columns!=1) return 12;
    document->edit("Installed last row",[&](turjan::Edit& edit) { edit.remove_table_row(table_id,0); });
    if(!document->snapshot()->tables.empty() || !document->undo() || !document->undo()) return 13;
    const auto& flow=document->snapshot()->paragraphs[0]->style.layout;
    if(!flow.keep_with_next || !flow.keep_lines || !flow.widow_control) return 11;
    // Installed whole-document replacement: identities start at the ID frontier.
    int replacements=0;
    auto replacement_events=document->observe([](void* context,const turjan::Change& change) noexcept {
        if(change.document_replaced) ++*static_cast<int*>(context);
    },&replacements);
    const auto first_replaced=document->checkpoint().next_id;
    auto replacement=std::make_shared<turjan::DocumentState>();
    replacement->paragraphs.push_back(std::make_shared<const turjan::Paragraph>(turjan::Paragraph{first_replaced,"Replaced"}));
    replacement->stories.push_back({turjan::body_story,turjan::StoryKind::body,0,{{turjan::BlockKind::paragraph,first_replaced}}});
    document->edit("Installed replacement",[&](turjan::Edit& edit) { edit.replace_document({replacement,first_replaced+1}); });
    if(document->snapshot()->paragraphs.size()!=1 || document->snapshot()->paragraphs[0]->text!="Replaced") return 20;
    if(!document->undo() || document->snapshot()->paragraphs[0]->text!="Installed component") return 22;
    if(replacements!=2 || !document->redo() || replacements!=3) return 23;
    if(!document->undo() || replacements!=4) return 24;
    return document->undo() ? 0 : 3;
}
