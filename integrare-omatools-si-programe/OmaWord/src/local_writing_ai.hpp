#pragma once

#include <QString>
#include <QStringList>

namespace omaword {

struct LocalAiModelStatus {
    bool omarchyFound = false;
    QString binaryPath;
    QString activeModel;
    QString summaryRo;
    QString summaryEn;
};

struct CorrectionResult {
    QString correctedText;
    QStringList changes; // summary bullet items in current language
    int totalFixes = 0;
};

enum class DocTemplateType {
    CerereOficiala,
    ScrisoareIntentie,
    EmailProfesional,
    Articol,
    RaportExecutiv,
    ProcesVerbal
};

struct TemplateRequest {
    DocTemplateType type = DocTemplateType::CerereOficiala;
    QString topic;
    QString recipient;
    QString sender;
    QString keyPoints;
    bool useRomanian = true;
};

enum class TranslateDirection {
    RoToEn,
    EnToRo
};

struct SummaryResult {
    QString headline;
    QStringList keyBullets;
    int originalWords = 0;
    int summaryWords = 0;
};

LocalAiModelStatus detectLocalOmarchyModels();
CorrectionResult correctAndImproveText(const QString &input, bool isRomanian = true);
QString generateTemplateHtml(const TemplateRequest &req);
QString translateDocumentText(const QString &input, TranslateDirection dir);
SummaryResult summarizeDocumentText(const QString &input, int maxBullets = 5);
QString templateTypeLabel(DocTemplateType type);

} // namespace omaword
