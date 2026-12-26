#include "local_writing_ai.hpp"
#include "i18n.hpp"
#include "spellcheck.hpp"

#include <QDate>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
#include <vector>

namespace omaword {

namespace {

QString preserveWordCase(const QString &src, const QString &dst) {
    if (src.isEmpty() || dst.isEmpty()) return dst;
    if (src == src.toUpper() && src.size() > 1) return dst.toUpper();
    if (src[0].isUpper()) return dst[0].toUpper() + dst.mid(1);
    return dst;
}

QString htmlEsc(const QString &s) {
    QString out = s;
    out.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    out.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    out.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    return out;
}

struct PhrasePair {
    const char *ro;
    const char *en;
};

const std::vector<PhrasePair> &bilingualPhrases() {
    static const std::vector<PhrasePair> pairs = {
        {"bună ziua", "good day"},
        {"vă mulțumesc", "thank you"},
        {"vă mulțumim", "thank you"},
        {"cu stimă", "sincerely"},
        {"cu respect", "respectfully"},
        {"în concluzie", "in conclusion"},
        {"în prezent", "currently"},
        {"de asemenea", "also"},
        {"în plus", "in addition"},
        {"pe de altă parte", "on the other hand"},
        {"pentru că", "because"},
        {"cu toate acestea", "however"},
        {"în vederea", "in order to"},
        {"conform cererii", "according to the request"},
        {"vă rog să", "please"},
        {"vă rugăm să", "please"},
        {"în atenția", "attention to"},
        {"proces-verbal", "meeting minutes"},
        {"raport executiv", "executive report"},
        {"scrisoare de intenție", "cover letter"},
        {"cerere oficială", "official request"},
        {"ordine de zi", "agenda"},
        {"rezumat executiv", "executive summary"},
        {"obiective principale", "main objectives"},
        {"pași următori", "next steps"},
        {"termen limită", "deadline"},
        {"bază de date", "database"},
        {"inteligență artificială", "artificial intelligence"},
        {"sistem de operare", "operating system"},
        {"document oficial", "official document"},
        {"date de contact", "contact details"},
        {"număr de telefon", "phone number"},
        {"adresă de email", "email address"},
        {"semnătură autorizată", "authorized signature"},
        {"analiză detaliată", "detailed analysis"},
        {"plan de acțiune", "action plan"},
        {"rezultate obținute", "results achieved"},
        {"indicatori de performanță", "performance indicators"},
        {"în așteptarea răspunsului", "awaiting your response"},
        {"vă stau la dispoziție", "I remain at your disposal"},
    };
    return pairs;
}

const QHash<QString, QString> &roToEnWords() {
    static const QHash<QString, QString> m = {
        {QStringLiteral("acest"), QStringLiteral("this")},
        {QStringLiteral("această"), QStringLiteral("this")},
        {QStringLiteral("aceasta"), QStringLiteral("this")},
        {QStringLiteral("aceste"), QStringLiteral("these")},
        {QStringLiteral("acești"), QStringLiteral("these")},
        {QStringLiteral("este"), QStringLiteral("is")},
        {QStringLiteral("sunt"), QStringLiteral("are")},
        {QStringLiteral("fost"), QStringLiteral("been")},
        {QStringLiteral("fi"), QStringLiteral("be")},
        {QStringLiteral("are"), QStringLiteral("has")},
        {QStringLiteral("avem"), QStringLiteral("we have")},
        {QStringLiteral("aveți"), QStringLiteral("you have")},
        {QStringLiteral("și"), QStringLiteral("and")},
        {QStringLiteral("si"), QStringLiteral("and")},
        {QStringLiteral("sau"), QStringLiteral("or")},
        {QStringLiteral("dar"), QStringLiteral("but")},
        {QStringLiteral("pentru"), QStringLiteral("for")},
        {QStringLiteral("cu"), QStringLiteral("with")},
        {QStringLiteral("fără"), QStringLiteral("without")},
        {QStringLiteral("în"), QStringLiteral("in")},
        {QStringLiteral("din"), QStringLiteral("from")},
        {QStringLiteral("la"), QStringLiteral("to")},
        {QStringLiteral("pe"), QStringLiteral("on")},
        {QStringLiteral("de"), QStringLiteral("of")},
        {QStringLiteral("către"), QStringLiteral("toward")},
        {QStringLiteral("după"), QStringLiteral("after")},
        {QStringLiteral("înainte"), QStringLiteral("before")},
        {QStringLiteral("până"), QStringLiteral("until")},
        {QStringLiteral("despre"), QStringLiteral("about")},
        {QStringLiteral("între"), QStringLiteral("between")},
        {QStringLiteral("sub"), QStringLiteral("under")},
        {QStringLiteral("peste"), QStringLiteral("over")},
        {QStringLiteral("dacă"), QStringLiteral("if")},
        {QStringLiteral("când"), QStringLiteral("when")},
        {QStringLiteral("unde"), QStringLiteral("where")},
        {QStringLiteral("care"), QStringLiteral("which")},
        {QStringLiteral("toate"), QStringLiteral("all")},
        {QStringLiteral("toți"), QStringLiteral("all")},
        {QStringLiteral("fiecare"), QStringLiteral("each")},
        {QStringLiteral("nu"), QStringLiteral("not")},
        {QStringLiteral("da"), QStringLiteral("yes")},
        {QStringLiteral("foarte"), QStringLiteral("very")},
        {QStringLiteral("mai"), QStringLiteral("more")},
        {QStringLiteral("nou"), QStringLiteral("new")},
        {QStringLiteral("nouă"), QStringLiteral("new")},
        {QStringLiteral("rapid"), QStringLiteral("fast")},
        {QStringLiteral("rapidă"), QStringLiteral("fast")},
        {QStringLiteral("bun"), QStringLiteral("good")},
        {QStringLiteral("bună"), QStringLiteral("good")},
        {QStringLiteral("important"), QStringLiteral("important")},
        {QStringLiteral("importantă"), QStringLiteral("important")},
        {QStringLiteral("complet"), QStringLiteral("complete")},
        {QStringLiteral("completă"), QStringLiteral("complete")},
        {QStringLiteral("corect"), QStringLiteral("correct")},
        {QStringLiteral("corectă"), QStringLiteral("correct")},
        {QStringLiteral("simplu"), QStringLiteral("simple")},
        {QStringLiteral("sigur"), QStringLiteral("secure")},
        {QStringLiteral("local"), QStringLiteral("local")},
        {QStringLiteral("document"), QStringLiteral("document")},
        {QStringLiteral("documentul"), QStringLiteral("the document")},
        {QStringLiteral("documente"), QStringLiteral("documents")},
        {QStringLiteral("raport"), QStringLiteral("report")},
        {QStringLiteral("raportul"), QStringLiteral("the report")},
        {QStringLiteral("proiect"), QStringLiteral("project")},
        {QStringLiteral("proiectul"), QStringLiteral("the project")},
        {QStringLiteral("echipă"), QStringLiteral("team")},
        {QStringLiteral("echipa"), QStringLiteral("the team")},
        {QStringLiteral("obiectiv"), QStringLiteral("objective")},
        {QStringLiteral("obiective"), QStringLiteral("objectives")},
        {QStringLiteral("rezultat"), QStringLiteral("result")},
        {QStringLiteral("rezultate"), QStringLiteral("results")},
        {QStringLiteral("rezumat"), QStringLiteral("summary")},
        {QStringLiteral("cuprins"), QStringLiteral("outline")},
        {QStringLiteral("pagină"), QStringLiteral("page")},
        {QStringLiteral("pagini"), QStringLiteral("pages")},
        {QStringLiteral("cuvânt"), QStringLiteral("word")},
        {QStringLiteral("cuvinte"), QStringLiteral("words")},
        {QStringLiteral("text"), QStringLiteral("text")},
        {QStringLiteral("textul"), QStringLiteral("the text")},
        {QStringLiteral("titlu"), QStringLiteral("title")},
        {QStringLiteral("secțiune"), QStringLiteral("section")},
        {QStringLiteral("tabel"), QStringLiteral("table")},
        {QStringLiteral("imagine"), QStringLiteral("image")},
        {QStringLiteral("antet"), QStringLiteral("header")},
        {QStringLiteral("subsol"), QStringLiteral("footer")},
        {QStringLiteral("aplicație"), QStringLiteral("application")},
        {QStringLiteral("aplicația"), QStringLiteral("the application")},
        {QStringLiteral("sistem"), QStringLiteral("system")},
        {QStringLiteral("sistemul"), QStringLiteral("the system")},
        {QStringLiteral("date"), QStringLiteral("data")},
        {QStringLiteral("informație"), QStringLiteral("information")},
        {QStringLiteral("informații"), QStringLiteral("information")},
        {QStringLiteral("analiză"), QStringLiteral("analysis")},
        {QStringLiteral("concluzie"), QStringLiteral("conclusion")},
        {QStringLiteral("concluzii"), QStringLiteral("conclusions")},
        {QStringLiteral("recomandare"), QStringLiteral("recommendation")},
        {QStringLiteral("recomandări"), QStringLiteral("recommendations")},
        {QStringLiteral("cerere"), QStringLiteral("request")},
        {QStringLiteral("solicit"), QStringLiteral("I request")},
        {QStringLiteral("solicităm"), QStringLiteral("we request")},
        {QStringLiteral("aprobare"), QStringLiteral("approval")},
        {QStringLiteral("răspuns"), QStringLiteral("response")},
        {QStringLiteral("scrisoare"), QStringLiteral("letter")},
        {QStringLiteral("mesaj"), QStringLiteral("message")},
        {QStringLiteral("utilizator"), QStringLiteral("user")},
        {QStringLiteral("utilizatori"), QStringLiteral("users")},
        {QStringLiteral("fișier"), QStringLiteral("file")},
        {QStringLiteral("fișiere"), QStringLiteral("files")},
        {QStringLiteral("timp"), QStringLiteral("time")},
        {QStringLiteral("astăzi"), QStringLiteral("today")},
        {QStringLiteral("mâine"), QStringLiteral("tomorrow")},
        {QStringLiteral("săptămână"), QStringLiteral("week")},
        {QStringLiteral("lună"), QStringLiteral("month")},
        {QStringLiteral("an"), QStringLiteral("year")},
        {QStringLiteral("ani"), QStringLiteral("years")},
        {QStringLiteral("număr"), QStringLiteral("number")},
        {QStringLiteral("calitate"), QStringLiteral("quality")},
        {QStringLiteral("performanță"), QStringLiteral("performance")},
        {QStringLiteral("securitate"), QStringLiteral("security")},
        {QStringLiteral("siguranță"), QStringLiteral("safety")},
        {QStringLiteral("dezvoltare"), QStringLiteral("development")},
        {QStringLiteral("implementare"), QStringLiteral("implementation")},
        {QStringLiteral("verificare"), QStringLiteral("verification")},
        {QStringLiteral("testare"), QStringLiteral("testing")},
        {QStringLiteral("evaluare"), QStringLiteral("evaluation")},
        {QStringLiteral("plan"), QStringLiteral("plan")},
        {QStringLiteral("etapă"), QStringLiteral("stage")},
        {QStringLiteral("etape"), QStringLiteral("stages")},
        {QStringLiteral("sarcină"), QStringLiteral("task")},
        {QStringLiteral("sarcini"), QStringLiteral("tasks")},
        {QStringLiteral("problemă"), QStringLiteral("issue")},
        {QStringLiteral("soluție"), QStringLiteral("solution")},
        {QStringLiteral("soluții"), QStringLiteral("solutions")},
        {QStringLiteral("România"), QStringLiteral("Romania")},
        {QStringLiteral("română"), QStringLiteral("Romanian")},
        {QStringLiteral("engleză"), QStringLiteral("English")},
        {QStringLiteral("mulțumesc"), QStringLiteral("thank you")},
        {QStringLiteral("salut"), QStringLiteral("hello")},
    };
    return m;
}

const QHash<QString, QString> &enToRoWords() {
    static const QHash<QString, QString> m = {
        {QStringLiteral("the"), QStringLiteral("")},
        {QStringLiteral("this"), QStringLiteral("acest")},
        {QStringLiteral("these"), QStringLiteral("aceste")},
        {QStringLiteral("is"), QStringLiteral("este")},
        {QStringLiteral("are"), QStringLiteral("sunt")},
        {QStringLiteral("was"), QStringLiteral("a fost")},
        {QStringLiteral("were"), QStringLiteral("au fost")},
        {QStringLiteral("be"), QStringLiteral("fi")},
        {QStringLiteral("been"), QStringLiteral("fost")},
        {QStringLiteral("has"), QStringLiteral("are")},
        {QStringLiteral("have"), QStringLiteral("au")},
        {QStringLiteral("will"), QStringLiteral("va")},
        {QStringLiteral("and"), QStringLiteral("și")},
        {QStringLiteral("or"), QStringLiteral("sau")},
        {QStringLiteral("but"), QStringLiteral("dar")},
        {QStringLiteral("for"), QStringLiteral("pentru")},
        {QStringLiteral("with"), QStringLiteral("cu")},
        {QStringLiteral("without"), QStringLiteral("fără")},
        {QStringLiteral("in"), QStringLiteral("în")},
        {QStringLiteral("from"), QStringLiteral("din")},
        {QStringLiteral("to"), QStringLiteral("către")},
        {QStringLiteral("on"), QStringLiteral("pe")},
        {QStringLiteral("of"), QStringLiteral("de")},
        {QStringLiteral("after"), QStringLiteral("după")},
        {QStringLiteral("before"), QStringLiteral("înainte")},
        {QStringLiteral("until"), QStringLiteral("până")},
        {QStringLiteral("about"), QStringLiteral("despre")},
        {QStringLiteral("between"), QStringLiteral("între")},
        {QStringLiteral("under"), QStringLiteral("sub")},
        {QStringLiteral("over"), QStringLiteral("peste")},
        {QStringLiteral("if"), QStringLiteral("dacă")},
        {QStringLiteral("when"), QStringLiteral("când")},
        {QStringLiteral("where"), QStringLiteral("unde")},
        {QStringLiteral("which"), QStringLiteral("care")},
        {QStringLiteral("all"), QStringLiteral("toate")},
        {QStringLiteral("each"), QStringLiteral("fiecare")},
        {QStringLiteral("not"), QStringLiteral("nu")},
        {QStringLiteral("yes"), QStringLiteral("da")},
        {QStringLiteral("very"), QStringLiteral("foarte")},
        {QStringLiteral("more"), QStringLiteral("mai")},
        {QStringLiteral("new"), QStringLiteral("nou")},
        {QStringLiteral("fast"), QStringLiteral("rapid")},
        {QStringLiteral("good"), QStringLiteral("bun")},
        {QStringLiteral("important"), QStringLiteral("important")},
        {QStringLiteral("complete"), QStringLiteral("complet")},
        {QStringLiteral("correct"), QStringLiteral("corect")},
        {QStringLiteral("simple"), QStringLiteral("simplu")},
        {QStringLiteral("secure"), QStringLiteral("sigur")},
        {QStringLiteral("local"), QStringLiteral("local")},
        {QStringLiteral("document"), QStringLiteral("document")},
        {QStringLiteral("documents"), QStringLiteral("documente")},
        {QStringLiteral("report"), QStringLiteral("raport")},
        {QStringLiteral("project"), QStringLiteral("proiect")},
        {QStringLiteral("team"), QStringLiteral("echipă")},
        {QStringLiteral("objective"), QStringLiteral("obiectiv")},
        {QStringLiteral("objectives"), QStringLiteral("obiective")},
        {QStringLiteral("result"), QStringLiteral("rezultat")},
        {QStringLiteral("results"), QStringLiteral("rezultate")},
        {QStringLiteral("summary"), QStringLiteral("rezumat")},
        {QStringLiteral("outline"), QStringLiteral("cuprins")},
        {QStringLiteral("page"), QStringLiteral("pagină")},
        {QStringLiteral("pages"), QStringLiteral("pagini")},
        {QStringLiteral("word"), QStringLiteral("cuvânt")},
        {QStringLiteral("words"), QStringLiteral("cuvinte")},
        {QStringLiteral("text"), QStringLiteral("text")},
        {QStringLiteral("title"), QStringLiteral("titlu")},
        {QStringLiteral("section"), QStringLiteral("secțiune")},
        {QStringLiteral("table"), QStringLiteral("tabel")},
        {QStringLiteral("image"), QStringLiteral("imagine")},
        {QStringLiteral("header"), QStringLiteral("antet")},
        {QStringLiteral("footer"), QStringLiteral("subsol")},
        {QStringLiteral("application"), QStringLiteral("aplicație")},
        {QStringLiteral("system"), QStringLiteral("sistem")},
        {QStringLiteral("data"), QStringLiteral("date")},
        {QStringLiteral("information"), QStringLiteral("informații")},
        {QStringLiteral("analysis"), QStringLiteral("analiză")},
        {QStringLiteral("conclusion"), QStringLiteral("concluzie")},
        {QStringLiteral("conclusions"), QStringLiteral("concluzii")},
        {QStringLiteral("recommendation"), QStringLiteral("recomandare")},
        {QStringLiteral("recommendations"), QStringLiteral("recomandări")},
        {QStringLiteral("request"), QStringLiteral("cerere")},
        {QStringLiteral("approval"), QStringLiteral("aprobare")},
        {QStringLiteral("response"), QStringLiteral("răspuns")},
        {QStringLiteral("letter"), QStringLiteral("scrisoare")},
        {QStringLiteral("message"), QStringLiteral("mesaj")},
        {QStringLiteral("user"), QStringLiteral("utilizator")},
        {QStringLiteral("users"), QStringLiteral("utilizatori")},
        {QStringLiteral("file"), QStringLiteral("fișier")},
        {QStringLiteral("files"), QStringLiteral("fișiere")},
        {QStringLiteral("time"), QStringLiteral("timp")},
        {QStringLiteral("today"), QStringLiteral("astăzi")},
        {QStringLiteral("tomorrow"), QStringLiteral("mâine")},
        {QStringLiteral("week"), QStringLiteral("săptămână")},
        {QStringLiteral("month"), QStringLiteral("lună")},
        {QStringLiteral("year"), QStringLiteral("an")},
        {QStringLiteral("years"), QStringLiteral("ani")},
        {QStringLiteral("number"), QStringLiteral("număr")},
        {QStringLiteral("quality"), QStringLiteral("calitate")},
        {QStringLiteral("performance"), QStringLiteral("performanță")},
        {QStringLiteral("security"), QStringLiteral("securitate")},
        {QStringLiteral("safety"), QStringLiteral("siguranță")},
        {QStringLiteral("development"), QStringLiteral("dezvoltare")},
        {QStringLiteral("implementation"), QStringLiteral("implementare")},
        {QStringLiteral("verification"), QStringLiteral("verificare")},
        {QStringLiteral("testing"), QStringLiteral("testare")},
        {QStringLiteral("evaluation"), QStringLiteral("evaluare")},
        {QStringLiteral("plan"), QStringLiteral("plan")},
        {QStringLiteral("stage"), QStringLiteral("etapă")},
        {QStringLiteral("stages"), QStringLiteral("etape")},
        {QStringLiteral("task"), QStringLiteral("sarcină")},
        {QStringLiteral("tasks"), QStringLiteral("sarcini")},
        {QStringLiteral("issue"), QStringLiteral("problemă")},
        {QStringLiteral("solution"), QStringLiteral("soluție")},
        {QStringLiteral("solutions"), QStringLiteral("soluții")},
        {QStringLiteral("romania"), QStringLiteral("România")},
        {QStringLiteral("romanian"), QStringLiteral("română")},
        {QStringLiteral("english"), QStringLiteral("engleză")},
        {QStringLiteral("hello"), QStringLiteral("salut")},
        {QStringLiteral("please"), QStringLiteral("vă rog")},
        {QStringLiteral("thanks"), QStringLiteral("mulțumesc")},
        {QStringLiteral("we"), QStringLiteral("noi")},
        {QStringLiteral("you"), QStringLiteral("dvs.")},
        {QStringLiteral("our"), QStringLiteral("nostru")},
        {QStringLiteral("your"), QStringLiteral("vostru")},
    };
    return m;
}

} // namespace

LocalAiModelStatus detectLocalOmarchyModels() {
    LocalAiModelStatus st;
    QString bin;
    if (QFileInfo::exists(QStringLiteral("/usr/bin/omarchy"))) {
        bin = QStringLiteral("/usr/bin/omarchy");
    } else {
        bin = QStandardPaths::findExecutable(QStringLiteral("omarchy"));
    }

    if (bin.isEmpty()) {
        st.summaryRo = QStringLiteral("Motor lingvistic offline local activ (fără cloud)");
        st.summaryEn = QStringLiteral("Local offline language engine active (no cloud)");
        return st;
    }

    st.omarchyFound = true;
    st.binaryPath = bin;

    QProcess proc;
    proc.start(bin, {QStringLiteral("models"), QStringLiteral("status")});
    if (proc.waitForFinished(1500) && proc.exitCode() == 0) {
        const QString out = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
        const QString firstLine = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts).value(0).trimmed();
        if (!firstLine.isEmpty() && !firstLine.toLower().contains(QStringLiteral("no model"))) {
            const QString clean = firstLine.section(QLatin1Char(' '), 0, 0).trimmed();
            st.activeModel = clean.left(32);
            st.summaryRo = QStringLiteral("Omarchy local detectat (%1)\nMotor offline RO/EN activ").arg(st.activeModel);
            st.summaryEn = QStringLiteral("Local Omarchy detected (%1)\nOffline RO/EN engine active").arg(st.activeModel);
            return st;
        }
    }

    st.summaryRo = QStringLiteral("Omarchy disponibil local · Motor offline RO/EN activ");
    st.summaryEn = QStringLiteral("Omarchy available locally · Offline RO/EN engine active");
    return st;
}

CorrectionResult correctAndImproveText(const QString &input, bool isRomanian) {
    CorrectionResult res;
    if (input.isEmpty()) {
        res.correctedText = input;
        return res;
    }

    QString text = input;
    int doubleSpacesFixed = 0;
    int repeatedWordsFixed = 0;
    int diacriticsFixed = 0;
    int typosFixed = 0;
    int punctFixed = 0;
    int capsFixed = 0;

    // 1. Spații multiple pe linie (păstrează paragrafele/liniile noi)
    QStringList lines = text.split(QLatin1Char('\n'));
    static const QRegularExpression multiSpaceRe(QStringLiteral(R"([ \t]{2,})"));
    static const QRegularExpression spaceBeforePunctRe(QStringLiteral(R"([ \t]+([,.;:!?]))"));
    static const QRegularExpression missingSpaceAfterPunctRe(QStringLiteral(R"(([,;:])([\p{L}]))"));

    for (QString &line : lines) {
        const QString trimmedRight = line.trimmed();
        if (trimmedRight.isEmpty()) {
            line.clear();
            continue;
        }
        QString cur = line.trimmed();

        auto mIt = multiSpaceRe.globalMatch(cur);
        while (mIt.hasNext()) { mIt.next(); ++doubleSpacesFixed; }
        cur.replace(multiSpaceRe, QStringLiteral(" "));

        auto pIt = spaceBeforePunctRe.globalMatch(cur);
        while (pIt.hasNext()) { pIt.next(); ++punctFixed; }
        cur.replace(spaceBeforePunctRe, QStringLiteral("\\1"));

        auto apIt = missingSpaceAfterPunctRe.globalMatch(cur);
        while (apIt.hasNext()) { apIt.next(); ++punctFixed; }
        cur.replace(missingSpaceAfterPunctRe, QStringLiteral("\\1 \\2"));

        // 2. Cuvinte consecutive repetate (ex: "este este")
        static const QRegularExpression repRe(QStringLiteral(R"(\b([\p{L}]{2,})\s+\1\b)"),
                                              QRegularExpression::CaseInsensitiveOption);
        QString prev;
        do {
            prev = cur;
            const auto rm = repRe.match(cur);
            if (rm.hasMatch()) {
                cur.replace(rm.capturedStart(), rm.capturedLength(), rm.captured(1));
                ++repeatedWordsFixed;
            }
        } while (cur != prev);

        // 3. Greșeli uzuale + restaurare diacritice românești
        const auto &typos = SpellChecker::commonTyposMap();
        const auto &diacs = SpellChecker::roDiacriticsMap();
        static const QRegularExpression wordRe(QStringLiteral(R"(\b([\p{L}]+(?:-[\p{L}]+)?)\b)"));
        QString rebuilt;
        qsizetype lastPos = 0;
        auto wit = wordRe.globalMatch(cur);
        while (wit.hasNext()) {
            const auto m = wit.next();
            rebuilt += cur.mid(lastPos, m.capturedStart(1) - lastPos);
            const QString w = m.captured(1);
            const QString lower = w.toLower();
            QString rep = w;
            if (typos.contains(lower)) {
                const QString fix = typos.value(lower);
                if (fix.toLower() != lower) {
                    rep = preserveWordCase(w, fix);
                    ++typosFixed;
                }
            } else if (isRomanian && diacs.contains(lower)) {
                const QString fix = diacs.value(lower);
                if (fix != w && fix.toLower() != lower) {
                    rep = fix[0].isUpper() ? fix : preserveWordCase(w, fix);
                    ++diacriticsFixed;
                }
            }
            rebuilt += rep;
            lastPos = m.capturedEnd(1);
        }
        rebuilt += cur.mid(lastPos);
        cur = rebuilt;

        // 4. Majusculă la început de propoziție
        bool capNext = true;
        for (int i = 0; i < cur.size(); ++i) {
            const QChar ch = cur[i];
            if (capNext && ch.isLetter()) {
                if (ch.isLower()) {
                    cur[i] = ch.toUpper();
                    ++capsFixed;
                }
                capNext = false;
            } else if (ch == QLatin1Char('.') || ch == QLatin1Char('!') || ch == QLatin1Char('?')) {
                capNext = true;
            }
        }

        // Normalizează sedilele vechi ş/ţ -> ș/ț cu virgulă jos
        const int oldCedilla = cur.count(QChar(0x015F)) + cur.count(QChar(0x0163)) +
                               cur.count(QChar(0x015E)) + cur.count(QChar(0x0162));
        if (oldCedilla > 0) {
            cur.replace(QChar(0x015F), QChar(0x0219));
            cur.replace(QChar(0x0163), QChar(0x021B));
            cur.replace(QChar(0x015E), QChar(0x0218));
            cur.replace(QChar(0x0162), QChar(0x021A));
            diacriticsFixed += oldCedilla;
        }

        line = cur;
    }

    res.correctedText = lines.join(QLatin1Char('\n'));
    res.totalFixes = diacriticsFixed + typosFixed + doubleSpacesFixed + repeatedWordsFixed + punctFixed + capsFixed;

    const bool ro = (currentLang() == Lang::RO);
    if (diacriticsFixed > 0)
        res.changes << (ro ? QStringLiteral("Diacritice românești restaurate: %1").arg(diacriticsFixed)
                           : QStringLiteral("Romanian diacritics restored: %1").arg(diacriticsFixed));
    if (typosFixed > 0)
        res.changes << (ro ? QStringLiteral("Greșeli de scriere corectate: %1").arg(typosFixed)
                           : QStringLiteral("Spelling typos fixed: %1").arg(typosFixed));
    if (repeatedWordsFixed > 0)
        res.changes << (ro ? QStringLiteral("Cuvinte repetate eliminate: %1").arg(repeatedWordsFixed)
                           : QStringLiteral("Repeated words removed: %1").arg(repeatedWordsFixed));
    if (doubleSpacesFixed > 0)
        res.changes << (ro ? QStringLiteral("Spații duble/multiple curățate: %1").arg(doubleSpacesFixed)
                           : QStringLiteral("Double/extra spaces cleaned: %1").arg(doubleSpacesFixed));
    if (punctFixed > 0)
        res.changes << (ro ? QStringLiteral("Spațiere punctuație corectată: %1").arg(punctFixed)
                           : QStringLiteral("Punctuation spacing fixed: %1").arg(punctFixed));
    if (capsFixed > 0)
        res.changes << (ro ? QStringLiteral("Majuscule la început de propoziție: %1").arg(capsFixed)
                           : QStringLiteral("Sentence capitalization fixed: %1").arg(capsFixed));
    if (res.changes.isEmpty())
        res.changes << (ro ? QStringLiteral("Textul este deja curat și bine formatat.")
                           : QStringLiteral("The text is already clean and properly formatted."));
    return res;
}

QString templateTypeLabel(DocTemplateType type) {
    switch (type) {
    case DocTemplateType::CerereOficiala:
        return i18n("Cerere oficială", "Official Request");
    case DocTemplateType::ScrisoareIntentie:
        return i18n("Scrisoare de intenție", "Cover Letter");
    case DocTemplateType::EmailProfesional:
        return i18n("Email profesional", "Professional Email");
    case DocTemplateType::Articol:
        return i18n("Articol", "Article");
    case DocTemplateType::RaportExecutiv:
        return i18n("Raport executiv", "Executive Report");
    case DocTemplateType::ProcesVerbal:
        return i18n("Proces-verbal", "Meeting Minutes");
    }
    return {};
}

QString generateTemplateHtml(const TemplateRequest &req) {
    const QString date = QDate::currentDate().toString(QStringLiteral("dd.MM.yyyy"));
    const QString topic = req.topic.trimmed().isEmpty()
        ? (req.useRomanian ? QStringLiteral("Subiectul documentului") : QStringLiteral("Document Subject"))
        : req.topic.trimmed();
    const QString recipient = req.recipient.trimmed().isEmpty()
        ? (req.useRomanian ? QStringLiteral("Conducerea instituției") : QStringLiteral("Management Team"))
        : req.recipient.trimmed();
    const QString sender = req.sender.trimmed().isEmpty()
        ? (req.useRomanian ? QStringLiteral("Nume și Prenume") : QStringLiteral("Your Name"))
        : req.sender.trimmed();
    const QStringList bullets = req.keyPoints.split(QLatin1Char('\n'), Qt::SkipEmptyParts);

    QString bulletHtml;
    if (!bullets.isEmpty()) {
        bulletHtml += QStringLiteral("<ul>");
        for (const QString &b : bullets) {
            bulletHtml += QStringLiteral("<li>%1</li>").arg(htmlEsc(b.trimmed()));
        }
        bulletHtml += QStringLiteral("</ul>");
    }

    if (!req.useRomanian) {
        switch (req.type) {
        case DocTemplateType::CerereOficiala:
            return QStringLiteral(
                "<h1>Official Request: %1</h1>"
                "<p><b>Date:</b> %2 &nbsp;|&nbsp; <b>To:</b> %3</p>"
                "<p>Dear %3,</p>"
                "<p>I, <b>%4</b>, respectfully submit this official request regarding <b>%1</b>. "
                "Please find the supporting details outlined below:</p>%5"
                "<p>I kindly ask for your review and formal confirmation at your earliest convenience.</p>"
                "<p>Sincerely,<br><b>%4</b></p>")
                .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                     bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Clear justification and expected outcome</li><li>Supporting documentation attached</li></ul>") : bulletHtml);
        case DocTemplateType::ScrisoareIntentie:
            return QStringLiteral(
                "<h1>Cover Letter — %1</h1>"
                "<p><b>Date:</b> %2 &nbsp;|&nbsp; <b>Recipient:</b> %3</p>"
                "<p>Dear %3,</p>"
                "<p>I am writing to express my strong interest in <b>%1</b>. My background combines hands-on execution, clear communication, and consistent delivery.</p>%5"
                "<p>I would welcome the opportunity to discuss how my experience can contribute directly to your team's goals.</p>"
                "<p>Best regards,<br><b>%4</b></p>")
                .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                     bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Proven record of delivering reliable results</li><li>Strong analytical and collaborative skills</li></ul>") : bulletHtml);
        case DocTemplateType::EmailProfesional:
            return QStringLiteral(
                "<h2>Subject: %1</h2>"
                "<p><b>To:</b> %3 &nbsp;|&nbsp; <b>Date:</b> %2</p>"
                "<p>Hello %3,</p>"
                "<p>I am reaching out regarding <b>%1</b>. Below is a concise summary of the key points:</p>%5"
                "<p>Please let me know if you need any further details or would like to schedule a short follow-up.</p>"
                "<p>Best regards,<br><b>%4</b></p>")
                .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                     bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Current status and verified milestones</li><li>Proposed next step and timeline</li></ul>") : bulletHtml);
        case DocTemplateType::Articol:
            return QStringLiteral(
                "<h1>%1</h1>"
                "<p><i>By %4 · %2</i></p>"
                "<h2>Introduction</h2>"
                "<p>This article explores <b>%1</b> and presents a structured perspective tailored for practical adoption.</p>"
                "<h2>Key Insights</h2>%5"
                "<h2>Conclusion</h2>"
                "<p>A clear, focused approach to <b>%1</b> improves quality, reduces complexity, and enables sustainable results.</p>")
                .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                     bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Core principle and why it matters</li><li>Practical implementation takeaways</li><li>Measurable outcomes to track</li></ul>") : bulletHtml);
        case DocTemplateType::RaportExecutiv:
            return QStringLiteral(
                "<h1>Executive Report: %1</h1>"
                "<p><b>Prepared by:</b> %4 &nbsp;|&nbsp; <b>Date:</b> %2 &nbsp;|&nbsp; <b>Audience:</b> %3</p>"
                "<h2>Executive Summary</h2>"
                "<p>This report summarizes the current status, risks, and strategic priorities for <b>%1</b>.</p>"
                "<h2>Key Findings</h2>%5"
                "<h2>Recommendations & Next Steps</h2>"
                "<p>Assign owners, review milestones weekly, and validate outcomes against agreed quality criteria.</p>")
                .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                     bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Progress aligned with quarterly milestones</li><li>Key risk mitigated through proactive review</li><li>Recommended budget/resource focus</li></ul>") : bulletHtml);
        case DocTemplateType::ProcesVerbal:
            return QStringLiteral(
                "<h1>Meeting Minutes — %1</h1>"
                "<p><b>Date:</b> %2 &nbsp;|&nbsp; <b>Participants:</b> %3 &nbsp;|&nbsp; <b>Recorder:</b> %4</p>"
                "<h2>Agenda & Decisions</h2>%5"
                "<h2>Action Items</h2>"
                "<p>Follow up on assigned owners and confirm completion before the next scheduled review.</p>")
                .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                     bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Reviewed project status and blockers</li><li>Approved next sprint priorities</li><li>Confirmed target delivery date</li></ul>") : bulletHtml);
        }
    }

    // Varianta implicită: română idiomatică
    switch (req.type) {
    case DocTemplateType::CerereOficiala:
        return QStringLiteral(
            "<h1>Cerere oficială: %1</h1>"
            "<p><b>Data:</b> %2 &nbsp;|&nbsp; <b>Către:</b> %3</p>"
            "<p>Stimate/Stimată <b>%3</b>,</p>"
            "<p>Subsemnatul/Subsemnata <b>%4</b>, vă adresez prezenta cerere cu privire la <b>%1</b>, "
            "solicitând analizarea și aprobarea aspectelor enumerate mai jos:</p>%5"
            "<p>Vă mulțumesc pentru atenție și aștept cu interes un răspuns oficial în termenul legal.</p>"
            "<p>Cu stimă,<br><b>%4</b></p>")
            .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                 bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Descrierea motivului și temeiului solicitării</li><li>Documente justificative atașate</li></ul>") : bulletHtml);

    case DocTemplateType::ScrisoareIntentie:
        return QStringLiteral(
            "<h1>Scrisoare de intenție — %1</h1>"
            "<p><b>Data:</b> %2 &nbsp;|&nbsp; <b>Destinatar:</b> %3</p>"
            "<p>Stimate/Stimată <b>%3</b>,</p>"
            "<p>Vă scriu pentru a-mi exprima interesul față de <b>%1</b>. Experiența acumulată îmbină "
            "rigurozitatea tehnică, comunicarea clară și livrarea constantă de rezultate.</p>%5"
            "<p>Aș aprecia oportunitatea unei discuții în care să detaliez modul în care pot contribui concret la obiectivele echipei dumneavoastră.</p>"
            "<p>Cu deosebit respect,<br><b>%4</b></p>")
            .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                 bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Rezultate verificabile în proiecte anterioare</li><li>Capacitate de organizare și colaborare eficientă</li></ul>") : bulletHtml);

    case DocTemplateType::EmailProfesional:
        return QStringLiteral(
            "<h2>Subiect: %1</h2>"
            "<p><b>Către:</b> %3 &nbsp;|&nbsp; <b>Data:</b> %2</p>"
            "<p>Bună ziua, %3,</p>"
            "<p>Vă scriu în legătură cu <b>%1</b>. Mai jos găsiți sinteza punctelor esențiale:</p>%5"
            "<p>Vă stau la dispoziție pentru orice detalii suplimentare sau pentru a stabili o scurtă discuție de confirmare.</p>"
            "<p>Toate cele bune,<br><b>%4</b></p>")
            .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                 bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Stadiul actual și rezultatele confirmate</li><li>Propunerea pentru următorul pas</li></ul>") : bulletHtml);

    case DocTemplateType::Articol:
        return QStringLiteral(
            "<h1>%1</h1>"
            "<p><i>Autor: %4 · %2</i></p>"
            "<h2>Introducere</h2>"
            "<p>Acest articol analizează tema <b>%1</b> și oferă o perspectivă clară, structurată și aplicabilă în practică.</p>"
            "<h2>Idei principale</h2>%5"
            "<h2>Concluzie</h2>"
            "<p>O abordare disciplinată și bine documentată a subiectului <b>%1</b> îmbunătățește calitatea și eficiența pe termen lung.</p>")
            .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                 bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Contextul actual și importanța temei</li><li>Măsuri practice și exemple concrete</li><li>Impactul estimat și recomandări</li></ul>") : bulletHtml);

    case DocTemplateType::RaportExecutiv:
        return QStringLiteral(
            "<h1>Raport executiv: %1</h1>"
            "<p><b>Întocmit de:</b> %4 &nbsp;|&nbsp; <b>Data:</b> %2 &nbsp;|&nbsp; <b>Destinatar:</b> %3</p>"
            "<h2>Rezumat executiv</h2>"
            "<p>Prezentul raport sintetizează stadiul curent, indicatorii cheie și prioritățile strategice pentru <b>%1</b>.</p>"
            "<h2>Constatări cheie</h2>%5"
            "<h2>Recomandări și pași următori</h2>"
            "<p>Se recomandă confirmarea responsabilităților, monitorizarea săptămânală a termenelor și validarea livrabilelor.</p>")
            .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                 bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Evoluție aliniată cu obiectivele trimestrului</li><li>Riscuri identificate și măsuri de prevenire</li><li>Priorități imediate pentru alocarea resurselor</li></ul>") : bulletHtml);

    case DocTemplateType::ProcesVerbal:
        return QStringLiteral(
            "<h1>Proces-verbal — %1</h1>"
            "<p><b>Data:</b> %2 &nbsp;|&nbsp; <b>Participanți:</b> %3 &nbsp;|&nbsp; <b>Secretar de ședință:</b> %4</p>"
            "<h2>Ordinea de zi și decizii</h2>%5"
            "<h2>Acțiuni stabilite</h2>"
            "<p>Responsabilii desemnați vor raporta stadiul îndeplinirii măsurilor la următoarea ședință programată.</p>")
            .arg(htmlEsc(topic), date, htmlEsc(recipient), htmlEsc(sender),
                 bulletHtml.isEmpty() ? QStringLiteral("<ul><li>Analiza stadiului curent al activităților</li><li>Aprobarea priorităților și termenelor limită</li><li>Stabilirea responsabilităților pentru etapa următoare</li></ul>") : bulletHtml);
    }
    return {};
}

QString translateDocumentText(const QString &input, TranslateDirection dir) {
    if (input.trimmed().isEmpty())
        return input;

    QString out = input;

    // 1. Înlocuiri de expresii/fraze complete (cele mai lungi primele)
    auto pairs = bilingualPhrases();
    std::sort(pairs.begin(), pairs.end(), [dir](const PhrasePair &a, const PhrasePair &b) {
        const QString sa = QString::fromUtf8(dir == TranslateDirection::RoToEn ? a.ro : a.en);
        const QString sb = QString::fromUtf8(dir == TranslateDirection::RoToEn ? b.ro : b.en);
        return sa.size() > sb.size();
    });

    for (const auto &p : pairs) {
        const QString src = QString::fromUtf8(dir == TranslateDirection::RoToEn ? p.ro : p.en);
        const QString dst = QString::fromUtf8(dir == TranslateDirection::RoToEn ? p.en : p.ro);
        QRegularExpression re(QStringLiteral(R"(\b%1\b)").arg(QRegularExpression::escape(src)),
                              QRegularExpression::CaseInsensitiveOption);
        qsizetype offset = 0;
        while (true) {
            const auto m = re.match(out, offset);
            if (!m.hasMatch()) break;
            const QString rep = preserveWordCase(m.captured(), dst);
            out.replace(m.capturedStart(), m.capturedLength(), rep);
            offset = m.capturedStart() + rep.size();
        }
    }

    // 2. Înlocuire cuvânt cu cuvânt păstrând structura paragrafelor și punctuația
    const auto &dict = (dir == TranslateDirection::RoToEn) ? roToEnWords() : enToRoWords();
    static const QRegularExpression wordRe(QStringLiteral(R"(\b([\p{L}]+)\b)"));
    QString rebuilt;
    qsizetype last = 0;
    auto it = wordRe.globalMatch(out);
    while (it.hasNext()) {
        const auto m = it.next();
        rebuilt += out.mid(last, m.capturedStart(1) - last);
        const QString w = m.captured(1);
        const QString low = w.toLower();
        if (dict.contains(low)) {
            const QString rep = dict.value(low);
            if (!rep.isEmpty()) {
                rebuilt += preserveWordCase(w, rep);
            }
        } else {
            rebuilt += w;
        }
        last = m.capturedEnd(1);
    }
    rebuilt += out.mid(last);

    // Curăță eventuale spații duble după omiterea articolului "the"
    static const QRegularExpression dblSp(QStringLiteral(R"((?<=\S) {2,})"));
    rebuilt.replace(dblSp, QStringLiteral(" "));
    return rebuilt;
}

SummaryResult summarizeDocumentText(const QString &input, int maxBullets) {
    SummaryResult res;
    const QString clean = input.trimmed();
    if (clean.isEmpty())
        return res;

    static const QRegularExpression wordRe(QStringLiteral(R"([\p{L}\p{N}]+)"));
    QHash<QString, int> freq;
    static const QSet<QString> stopWords = {
        QStringLiteral("si"), QStringLiteral("și"), QStringLiteral("in"), QStringLiteral("în"),
        QStringLiteral("la"), QStringLiteral("de"), QStringLiteral("din"), QStringLiteral("pe"),
        QStringLiteral("cu"), QStringLiteral("ca"), QStringLiteral("că"), QStringLiteral("sa"),
        QStringLiteral("să"), QStringLiteral("se"), QStringLiteral("un"), QStringLiteral("una"),
        QStringLiteral("o"), QStringLiteral("este"), QStringLiteral("sunt"), QStringLiteral("pentru"),
        QStringLiteral("care"), QStringLiteral("mai"), QStringLiteral("sau"), QStringLiteral("dar"),
        QStringLiteral("nu"), QStringLiteral("ce"), QStringLiteral("al"), QStringLiteral("ale"),
        QStringLiteral("the"), QStringLiteral("and"), QStringLiteral("for"), QStringLiteral("with"),
        QStringLiteral("that"), QStringLiteral("this"), QStringLiteral("from"), QStringLiteral("are"),
        QStringLiteral("was"), QStringLiteral("were"), QStringLiteral("have"), QStringLiteral("has"),
        QStringLiteral("will"), QStringLiteral("not"), QStringLiteral("but"), QStringLiteral("can"),
    };

    auto wit = wordRe.globalMatch(clean);
    while (wit.hasNext()) {
        const QString w = wit.next().captured().toLower();
        ++res.originalWords;
        if (w.size() >= 4 && !stopWords.contains(w)) {
            freq[w] += 1;
        }
    }

    // Împarte pe propoziții
    static const QRegularExpression sentSplit(QStringLiteral(R"((?<=[.!?])\s+|\n+)"));
    const QStringList rawSents = clean.split(sentSplit, Qt::SkipEmptyParts);
    struct ScoredSent {
        int index = 0;
        double score = 0.0;
        QString text;
    };
    std::vector<ScoredSent> scored;
    for (int i = 0; i < rawSents.size(); ++i) {
        const QString s = rawSents[i].trimmed();
        if (s.size() < 20) continue;
        double sc = 0.0;
        int wCount = 0;
        auto sit = wordRe.globalMatch(s);
        while (sit.hasNext()) {
            const QString w = sit.next().captured().toLower();
            ++wCount;
            if (freq.contains(w)) sc += freq.value(w);
        }
        if (wCount > 0) {
            sc /= std::sqrt(static_cast<double>(wCount));
            if (i == 0) sc *= 1.25; // bonus introductiv
            scored.push_back({i, sc, s});
        }
    }

    if (scored.empty()) {
        res.headline = clean.left(140);
        res.keyBullets << clean.left(200);
        res.summaryWords = res.originalWords;
        return res;
    }

    std::sort(scored.begin(), scored.end(), [](const ScoredSent &a, const ScoredSent &b) {
        return a.score > b.score;
    });

    const int take = std::min(maxBullets, static_cast<int>(scored.size()));
    std::vector<ScoredSent> picked(scored.begin(), scored.begin() + take);
    std::sort(picked.begin(), picked.end(), [](const ScoredSent &a, const ScoredSent &b) {
        return a.index < b.index;
    });

    res.headline = picked.front().text;
    for (const auto &ps : picked) {
        res.keyBullets << ps.text;
        auto cw = wordRe.globalMatch(ps.text);
        while (cw.hasNext()) { cw.next(); ++res.summaryWords; }
    }
    return res;
}

} // namespace omaword
