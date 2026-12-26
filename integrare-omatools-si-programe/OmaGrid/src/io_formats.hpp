#pragma once

#include "workbook.hpp"

#include <QString>

namespace omagrid::io {

// Universal dispatcher by extension (.csv, .tsv, .xlsx, .ods)
bool loadWorkbook(const QString &path, Workbook &wb, QString &errOut);
bool saveWorkbook(const QString &path, const Workbook &wb, QString &errOut);

// CSV (UTF-8, auto-detect delimiter, RFC 4180 quoting)
bool loadCsv(const QString &path, Workbook &wb, QString &errOut);
bool saveCsv(const QString &path, const Workbook &wb, int sheetIdx, QString &errOut,
             QChar delimiter = QChar(','));

// Native Excel OOXML (.xlsx) using libzip + pugixml
bool loadXlsx(const QString &path, Workbook &wb, QString &errOut);
bool saveXlsx(const QString &path, const Workbook &wb, QString &errOut);

// OpenDocument (.ods) via LibreOffice headless bridge (using isolated UserInstallation)
bool isLibreOfficeAvailable();
bool loadOds(const QString &path, Workbook &wb, QString &errOut);
bool saveOds(const QString &path, const Workbook &wb, QString &errOut);

// Direct styled PDF export via QPrinter (PdfFormat)
bool exportPdf(const QString &path, const Workbook &wb, int sheetIdx, QString &errOut);

} // namespace omagrid::io
