// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include <algorithm>

namespace turjan::docx {
// Position-derived condition caches do not become a second style authority.
// Validate their standard bit representation and report this normalization.
void table_condition(Node properties,Context& context) {
    const auto node=child(properties,"cnfStyle");if(!node) return;
    const auto bits=attr(node,"val");
    if(!bits.empty() && (bits.size()!=12 || bits.find_first_not_of("01")!=bits.npos)) throw std::invalid_argument("Invalid table condition mask");
    for(auto attribute:node.attributes()) {
        const auto key=local(attribute.name());if(key=="val" || key=="xmlns" || std::string_view(attribute.name()).starts_with("xmlns:")) continue;
        const std::string names=" firstRow lastRow firstColumn lastColumn oddVBand evenVBand oddHBand evenHBand firstRowFirstColumn firstRowLastColumn lastRowFirstColumn lastRowLastColumn ";
        if(names.find(" "+key+" ")==names.npos) context.issue("table-condition-property",context.part,key);
        const std::string_view value=attribute.value();
        if(value!="0" && value!="1" && value!="true" && value!="false" && value!="on" && value!="off") throw std::invalid_argument("Invalid table condition boolean");
    }
    context.issue("table-condition-resolved",context.part,"Condition caches resolved from table look and cell position",DocxIssueKind::information);
}
// Materialize table conditions in Office precedence order: whole table, bands,
// columns, rows, corners. Direct source cell/run properties are applied afterward.
std::vector<Node> table_style_layers(const std::vector<Node>& styles,const Table& table,
    std::size_t row,std::size_t column,std::size_t span) {
    const auto& p=table.properties;int row_band=1,column_band=1;
    for(auto style:styles) {
        row_band=integer(child(child(style,"tblPr"),"tblStyleRowBandSize"),"val",row_band);
        column_band=integer(child(child(style,"tblPr"),"tblStyleColBandSize"),"val",column_band);
    }
    if(row_band<0 || column_band<0) throw std::invalid_argument("Negative table style band size");
    const auto leading_rows=p.header_row ? std::max<std::size_t>(1,table.header_rows) : 0;
    const bool first_row=p.header_row && row<leading_rows,last_row=p.total_row && row+1==table.rows;
    const bool first_column=p.first_column && column==0,last_column=p.last_column && column+span==table.columns;
    std::vector<std::string> conditions{"wholeTable"};
    if(p.banded_rows && row_band && !first_row && !last_row)
        conditions.push_back(((row-leading_rows)/row_band)%2 ? "band2Horz" : "band1Horz");
    if(p.banded_columns && column_band && !first_column && !last_column)
        conditions.push_back(((column-(p.first_column ? 1 : 0))/column_band)%2 ? "band2Vert" : "band1Vert");
    if(first_column) conditions.push_back("firstCol");if(last_column) conditions.push_back("lastCol");
    if(first_row) conditions.push_back("firstRow");if(last_row) conditions.push_back("lastRow");
    if(first_row && first_column) conditions.push_back("nwCell");if(first_row && last_column) conditions.push_back("neCell");
    if(last_row && first_column) conditions.push_back("swCell");if(last_row && last_column) conditions.push_back("seCell");
    std::vector<Node> result=styles;
    for(const auto& type:conditions) for(auto style:styles) for(auto layer:style.children())
        if(is_word(layer,"tblStylePr") && attr(layer,"type")==type) result.push_back(layer);
    return result;
}
}
