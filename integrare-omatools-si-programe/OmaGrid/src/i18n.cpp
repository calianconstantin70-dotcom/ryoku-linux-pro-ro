#include "i18n.hpp"

#include <QHash>

namespace omagrid {

namespace {
struct Pair {
    const char *ro;
    const char *en;
};

const QHash<QByteArray, Pair> &table() {
    static const QHash<QByteArray, Pair> kTable = {
        // App & Top bar
        {"app.title", {"OmaGrid — Studio Calcul Tabelar", "OmaGrid — Spreadsheet Studio"}},
        {"top.new", {"Nou", "New"}},
        {"top.open", {"Deschide", "Open"}},
        {"top.save", {"Salvează", "Save"}},
        {"top.save_as", {"Salvează ca…", "Save As…"}},
        {"top.pdf", {"PDF", "PDF"}},
        {"top.pdf_tip", {"Exportă foaia activă în PDF", "Export active sheet to PDF"}},
        {"top.undo", {"Anulează", "Undo"}},
        {"top.redo", {"Refă", "Redo"}},
        {"top.chart", {"Grafic", "Chart"}},
        {"top.ai", {"AI Local", "Local AI"}},
        {"top.lang_tip", {"Comută limba interfeței (RO / EN)", "Switch interface language (RO / EN)"}},

        // Formatting toolbar
        {"fmt.font_tip", {"Fontul celulei", "Cell font family"}},
        {"fmt.size_tip", {"Mărimea fontului", "Font size"}},
        {"fmt.bold_tip", {"Aldin (Ctrl+B)", "Bold (Ctrl+B)"}},
        {"fmt.italic_tip", {"Cursiv (Ctrl+I)", "Italic (Ctrl+I)"}},
        {"fmt.underline_tip", {"Subliniat (Ctrl+U)", "Underline (Ctrl+U)"}},
        {"fmt.text_color_tip", {"Culoare text", "Text color"}},
        {"fmt.bg_color_tip", {"Culoare fundal", "Fill color"}},
        {"fmt.align_l_tip", {"Aliniere stânga", "Align left"}},
        {"fmt.align_c_tip", {"Aliniere centru", "Align center"}},
        {"fmt.align_r_tip", {"Aliniere dreapta", "Align right"}},
        {"fmt.borders_tip", {"Comută chenarele celulelor selectate", "Toggle cell borders"}},
        {"fmt.dec_minus_tip", {"Mai puține zecimale", "Decrease decimals"}},
        {"fmt.dec_plus_tip", {"Mai multe zecimale", "Increase decimals"}},
        {"fmt.ins_row", {"+Rând", "+Row"}},
        {"fmt.del_row", {"−Rând", "−Row"}},
        {"fmt.ins_col", {"+Col", "+Col"}},
        {"fmt.del_col", {"−Col", "−Col"}},
        {"fmt.ins_row_tip", {"Inserează un rând deasupra", "Insert row above"}},
        {"fmt.del_row_tip", {"Șterge rândul selectat", "Delete selected row"}},
        {"fmt.ins_col_tip", {"Inserează o coloană la stânga", "Insert column left"}},
        {"fmt.del_col_tip", {"Șterge coloana selectată", "Delete selected column"}},
        {"fmt.sort_az", {"A-Z", "A-Z"}},
        {"fmt.sort_za", {"Z-A", "Z-A"}},
        {"fmt.sort_az_tip", {"Sortează crescător după coloana activă", "Sort ascending by active column"}},
        {"fmt.sort_za_tip", {"Sortează descrescător după coloana activă", "Sort descending by active column"}},
        {"fmt.find", {"Găsește", "Find"}},
        {"fmt.find_tip", {"Găsește în foaie (Ctrl+F)", "Find in sheet (Ctrl+F)"}},
        {"fmt.templates", {"Șabloane", "Templates"}},
        {"fmt.tpl_budget", {"Buget Lunar RON", "Monthly Budget RON"}},
        {"fmt.tpl_invoice", {"Factură RO (TVA 19%)", "RO Invoice (19% VAT)"}},
        {"fmt.tpl_inventory", {"Inventar Stoc", "Stock Inventory"}},
        {"fmt.tpl_grades", {"Catalog Note", "Grade Book"}},

        // Number formats
        {"num.general", {"General", "General"}},
        {"num.number", {"Număr", "Number"}},
        {"num.ron", {"RON", "RON"}},
        {"num.eur", {"EUR", "EUR"}},
        {"num.gbp", {"GBP", "GBP"}},
        {"num.percent", {"Procent %", "Percent %"}},
        {"num.date", {"Dată", "Date"}},

        // Find bar
        {"find.placeholder", {"Găsește text sau valoare…", "Find text or value…"}},
        {"find.next", {"Următorul", "Next"}},
        {"find.prev", {"Anteriorul", "Prev"}},
        {"find.close", {"Închide", "Close"}},
        {"find.not_found", {"Niciun rezultat găsit.", "No matches found."}},
        {"find.match_fmt", {"%1 / %2 potriviri", "%1 / %2 matches"}},

        // Formula bar
        {"fx.addr_tip", {"Adresa celulei active (scrie e.g. B12 + Enter pentru salt)", "Active cell address (type e.g. B12 + Enter to jump)"}},
        {"fx.input_tip", {"Funcții: SUM, AVERAGE, MIN, MAX, COUNT, COUNTA, IF, ROUND, ABS, SQRT, POWER, MEDIAN, PRODUCT, CONCAT, TODAY, LEN, UPPER, LOWER",
                          "Functions: SUM, AVERAGE, MIN, MAX, COUNT, COUNTA, IF, ROUND, ABS, SQRT, POWER, MEDIAN, PRODUCT, CONCAT, TODAY, LEN, UPPER, LOWER"}},
        {"fx.placeholder", {"Valoare sau formulă (ex: =SUM(B2:B10))", "Value or formula (e.g. =SUM(B2:B10))"}},

        // Sheets
        {"sheet.default_prefix", {"Foaie", "Sheet"}},
        {"sheet.add_tip", {"Adaugă foaie nouă", "Add new sheet"}},
        {"sheet.rename", {"Redenumește", "Rename"}},
        {"sheet.duplicate", {"Duplică", "Duplicate"}},
        {"sheet.delete", {"Șterge", "Delete"}},
        {"sheet.rename_title", {"Redenumire foaie", "Rename sheet"}},
        {"sheet.rename_prompt", {"Nume nou pentru foaie:", "New sheet name:"}},
        {"sheet.last_sheet_warn", {"Registrul trebuie să conțină cel puțin o foaie.", "Workbook must contain at least one sheet."}},

        // Right studio dock
        {"panel.chart_tab", {"Grafic", "Chart"}},
        {"panel.ai_tab", {"AI Local Studio", "Local AI Studio"}},

        // Charts
        {"chart.title", {"Grafic interactiv", "Interactive Chart"}},
        {"chart.title_placeholder", {"Titlu grafic…", "Chart title…"}},
        {"chart.type_bar", {"Bare", "Bar"}},
        {"chart.type_line", {"Linii", "Line"}},
        {"chart.type_pie", {"Plăcintă", "Pie"}},
        {"chart.update", {"Actualizează", "Refresh"}},
        {"chart.export_png", {"Exportă PNG", "Export PNG"}},
        {"chart.no_data", {"Selectează o zonă numerică cu etichete (ex. A2:B8).", "Select a numeric range with labels (e.g. A2:B8)."}},
        {"chart.default_title", {"Distribuție date", "Data Distribution"}},
        {"chart.saved_png", {"Grafic exportat PNG: %1", "Chart exported PNG: %1"}},

        // AI Local Studio
        {"ai.badge", {"AI Local Studio (offline)", "Local AI Studio (offline)"}},
        {"ai.status_ready", {"Mod offline activ • Zero cloud", "Offline mode active • Zero cloud"}},
        {"ai.omarchy_found", {"omarchy models detectat (%1)", "omarchy models detected (%1)"}},
        {"ai.omarchy_none", {"Motor euristic local RO/EN activ", "Local RO/EN heuristic engine active"}},
        {"ai.gen_title", {"Generator de Formule", "Formula Generator"}},
        {"ai.gen_placeholder", {"Ex: \"suma coloanei B\", \"media B2:B10\", \"dacă B2 > 100 atunci Mare altfel Mic\"",
                                "E.g.: \"sum of column B\", \"average B2:B10\", \"if B2 > 100 then High else Low\""}},
        {"ai.gen_btn", {"Generează formulă", "Generate Formula"}},
        {"ai.insert_btn", {"Inserează în celula activă", "Insert into active cell"}},
        {"ai.analyze_title", {"Analizează Tabelul", "Analyze Table"}},
        {"ai.analyze_btn", {"Analizează foaia / selecția", "Analyze sheet / selection"}},
        {"ai.empty_prompt", {"Scrie o cerință în limba română sau engleză.", "Type a request in Romanian or English."}},
        {"ai.inserted", {"Formulă inserată în %1: %2", "Formula inserted into %1: %2"}},
        {"ai.no_formula", {"Nu am recunoscut încă tiparul. Încearcă: suma coloanei B, media B2:B10, maximul din C, dacă B2>100 atunci Da altfel Nu.",
                           "Pattern not recognized yet. Try: sum of column B, average B2:B10, max of C, if B2>100 then Yes else No."}},

        // Status bar
        {"status.ready", {"Gata", "Ready"}},
        {"status.cells", {"Celule", "Cells"}},
        {"status.sum", {"Suma", "Sum"}},
        {"status.avg", {"Media", "Avg"}},
        {"status.min", {"Min", "Min"}},
        {"status.max", {"Max", "Max"}},
        {"status.opened", {"Deschis: %1", "Opened: %1"}},
        {"status.saved", {"Salvat: %1", "Saved: %1"}},
        {"status.pdf_exported", {"PDF exportat: %1", "PDF exported: %1"}},
        {"status.error", {"Eroare: %1", "Error: %1"}},
        {"status.copied", {"Copiat în clipboard (TSV)", "Copied to clipboard (TSV)"}},
        {"status.pasted", {"Lipit din clipboard", "Pasted from clipboard"}},
        {"status.sorted", {"Sortat după coloana %1", "Sorted by column %1"}},
        {"status.template_loaded", {"Șablon încărcat: %1", "Template loaded: %1"}},
        {"status.untitled", {"Registru_nou", "Untitled"}},
        {"status.modified", {"Modificat", "Modified"}},

        // Dialogs
        {"dlg.open_title", {"Deschide registru de calcul", "Open Spreadsheet"}},
        {"dlg.save_title", {"Salvează registru de calcul", "Save Spreadsheet"}},
        {"dlg.pdf_title", {"Exportă PDF", "Export PDF"}},
        {"dlg.png_title", {"Exportă grafic PNG", "Export Chart PNG"}},
        {"dlg.unsaved_title", {"Modificări nesalvate", "Unsaved Changes"}},
        {"dlg.unsaved_msg", {"Ai modificări nesalvate. Vrei să continui fără salvare?",
                             "You have unsaved changes. Continue without saving?"}},
        {"dlg.filter_open", {"Toate formatele (*.xlsx *.csv *.ods *.tsv);;Excel (*.xlsx);;CSV UTF-8 (*.csv *.tsv);;OpenDocument (*.ods)",
                             "All formats (*.xlsx *.csv *.ods *.tsv);;Excel (*.xlsx);;CSV UTF-8 (*.csv *.tsv);;OpenDocument (*.ods)"}},
        {"dlg.filter_save", {"Excel (*.xlsx);;CSV UTF-8 (*.csv);;OpenDocument (*.ods)",
                             "Excel (*.xlsx);;CSV UTF-8 (*.csv);;OpenDocument (*.ods)"}},

        // Formula errors tooltips
        {"err.div0", {"Eroare: împărțire la zero (#DIV/0!)", "Error: division by zero (#DIV/0!)"}},
        {"err.ref", {"Eroare: referință invalidă (#REF!)", "Error: invalid reference (#REF!)"}},
        {"err.circ", {"Eroare: referință circulară (#CIRC!)", "Error: circular reference (#CIRC!)"}},
        {"err.name", {"Eroare: funcție necunoscută (#NAME?)", "Error: unknown function (#NAME?)"}},
        {"err.value", {"Eroare: tip de valoare incompatibil (#VALUE!)", "Error: incompatible value (#VALUE!)"}},
        {"err.na", {"Eroare: valoare indisponibilă (#N/A)", "Error: value not available (#N/A)"}},
    };
    return kTable;
}
} // namespace

I18n &I18n::instance() {
    static I18n s;
    return s;
}

I18n::I18n(QObject *parent) : QObject(parent) {}

void I18n::setLang(Lang l) {
    if (m_lang == l)
        return;
    m_lang = l;
    emit languageChanged(m_lang);
}

void I18n::toggle() {
    setLang(m_lang == Lang::RO ? Lang::EN : Lang::RO);
}

QString I18n::translate(const char *key) const {
    const auto it = table().constFind(QByteArray::fromRawData(key, qstrlen(key)));
    if (it == table().cend())
        return QString::fromUtf8(key);
    return QString::fromUtf8(m_lang == Lang::RO ? it->ro : it->en);
}

} // namespace omagrid
