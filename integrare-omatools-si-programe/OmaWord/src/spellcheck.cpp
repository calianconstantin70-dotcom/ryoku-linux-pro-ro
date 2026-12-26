#include "spellcheck.hpp"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextStream>
#include <hunspell/hunspell.hxx>

namespace omaword {

namespace {

QStringList hunspellSearchDirs() {
    QStringList dirs;
    dirs << QStringLiteral("/usr/share/hunspell");
    dirs << QStringLiteral("/usr/share/myspell/dicts");
    dirs << QStringLiteral("/usr/local/share/hunspell");
    dirs << QDir::homePath() + QStringLiteral("/.local/share/hunspell");
    return dirs;
}

Hunspell *tryLoadHunspell(const QStringList &baseNames) {
    for (const QString &dir : hunspellSearchDirs()) {
        for (const QString &base : baseNames) {
            const QString aff = dir + QLatin1Char('/') + base + QStringLiteral(".aff");
            const QString dic = dir + QLatin1Char('/') + base + QStringLiteral(".dic");
            if (QFileInfo::exists(aff) && QFileInfo::exists(dic)) {
                return new Hunspell(aff.toLocal8Bit().constData(), dic.toLocal8Bit().constData());
            }
        }
    }
    return nullptr;
}

} // namespace

const QHash<QString, QString> &SpellChecker::roDiacriticsMap() {
    static const QHash<QString, QString> map = {
        // Cuvinte frecvente / funcționale (neambigue în context românesc)
        {QStringLiteral("si"), QStringLiteral("și")},
        {QStringLiteral("in"), QStringLiteral("în")},
        {QStringLiteral("catre"), QStringLiteral("către")},
        {QStringLiteral("dupa"), QStringLiteral("după")},
        {QStringLiteral("fara"), QStringLiteral("fără")},
        {QStringLiteral("pana"), QStringLiteral("până")},
        {QStringLiteral("daca"), QStringLiteral("dacă")},
        {QStringLiteral("decat"), QStringLiteral("decât")},
        {QStringLiteral("cand"), QStringLiteral("când")},
        {QStringLiteral("atat"), QStringLiteral("atât")},
        {QStringLiteral("atatia"), QStringLiteral("atâția")},
        {QStringLiteral("atatea"), QStringLiteral("atâtea")},
        {QStringLiteral("aceeasi"), QStringLiteral("aceeași")},
        {QStringLiteral("acelasi"), QStringLiteral("același")},
        {QStringLiteral("aceiasi"), QStringLiteral("aceiași")},
        {QStringLiteral("aceleasi"), QStringLiteral("aceleași")},
        {QStringLiteral("toata"), QStringLiteral("toată")},
        {QStringLiteral("cativa"), QStringLiteral("câțiva")},
        {QStringLiteral("cateva"), QStringLiteral("câteva")},
        {QStringLiteral("cati"), QStringLiteral("câți")},
        {QStringLiteral("cate"), QStringLiteral("câte")},
        {QStringLiteral("langa"), QStringLiteral("lângă")},
        {QStringLiteral("inauntru"), QStringLiteral("înăuntru")},
        {QStringLiteral("inainte"), QStringLiteral("înainte")},
        {QStringLiteral("inapoi"), QStringLiteral("înapoi")},
        {QStringLiteral("intrucat"), QStringLiteral("întrucât")},
        {QStringLiteral("totusi"), QStringLiteral("totuși")},
        {QStringLiteral("iarasi"), QStringLiteral("iarăși")},
        {QStringLiteral("inca"), QStringLiteral("încă")},
        {QStringLiteral("insusi"), QStringLiteral("însuși")},
        {QStringLiteral("insasi"), QStringLiteral("însăși")},
        {QStringLiteral("insiva"), QStringLiteral("înșivă")},
        {QStringLiteral("intotdeauna"), QStringLiteral("întotdeauna")},
        {QStringLiteral("niciodata"), QStringLiteral("niciodată")},
        {QStringLiteral("vreodata"), QStringLiteral("vreodată")},
        {QStringLiteral("odinioara"), QStringLiteral("odinioară")},
        {QStringLiteral("deja"), QStringLiteral("deja")},
        {QStringLiteral("astazi"), QStringLiteral("astăzi")},
        {QStringLiteral("maine"), QStringLiteral("mâine")},
        {QStringLiteral("poimaine"), QStringLiteral("poimâine")},
        {QStringLiteral("saptamana"), QStringLiteral("săptămână")},
        {QStringLiteral("saptamani"), QStringLiteral("săptămâni")},
        {QStringLiteral("dimineata"), QStringLiteral("dimineața")},
        {QStringLiteral("seara"), QStringLiteral("seara")},
        // Nume proprii și țară/limbi
        {QStringLiteral("romania"), QStringLiteral("România")},
        {QStringLiteral("romaniei"), QStringLiteral("României")},
        {QStringLiteral("romana"), QStringLiteral("română")},
        {QStringLiteral("romanesc"), QStringLiteral("românesc")},
        {QStringLiteral("romaneasca"), QStringLiteral("românească")},
        {QStringLiteral("romanesti"), QStringLiteral("românești")},
        {QStringLiteral("bucuresti"), QStringLiteral("București")},
        {QStringLiteral("iasi"), QStringLiteral("Iași")},
        {QStringLiteral("timisoara"), QStringLiteral("Timișoara")},
        {QStringLiteral("brasov"), QStringLiteral("Brașov")},
        {QStringLiteral("constanta"), QStringLiteral("Constanța")},
        {QStringLiteral("galati"), QStringLiteral("Galați")},
        {QStringLiteral("ploiesti"), QStringLiteral("Ploiești")},
        {QStringLiteral("pitesti"), QStringLiteral("Pitești")},
        {QStringLiteral("targoviste"), QStringLiteral("Târgoviște")},
        // Substantive -ție / -țiuni / -tate / -ări
        {QStringLiteral("aplicatie"), QStringLiteral("aplicație")},
        {QStringLiteral("aplicatia"), QStringLiteral("aplicația")},
        {QStringLiteral("aplicatii"), QStringLiteral("aplicații")},
        {QStringLiteral("aplicatiile"), QStringLiteral("aplicațiile")},
        {QStringLiteral("documentatie"), QStringLiteral("documentație")},
        {QStringLiteral("documentatia"), QStringLiteral("documentația")},
        {QStringLiteral("informatie"), QStringLiteral("informație")},
        {QStringLiteral("informatia"), QStringLiteral("informația")},
        {QStringLiteral("informatii"), QStringLiteral("informații")},
        {QStringLiteral("informatiile"), QStringLiteral("informațiile")},
        {QStringLiteral("solutie"), QStringLiteral("soluție")},
        {QStringLiteral("solutia"), QStringLiteral("soluția")},
        {QStringLiteral("solutii"), QStringLiteral("soluții")},
        {QStringLiteral("actiune"), QStringLiteral("acțiune")},
        {QStringLiteral("actiunea"), QStringLiteral("acțiunea")},
        {QStringLiteral("actiuni"), QStringLiteral("acțiuni")},
        {QStringLiteral("functie"), QStringLiteral("funcție")},
        {QStringLiteral("functia"), QStringLiteral("funcția")},
        {QStringLiteral("functii"), QStringLiteral("funcții")},
        {QStringLiteral("functionalitate"), QStringLiteral("funcționalitate")},
        {QStringLiteral("functionalitati"), QStringLiteral("funcționalități")},
        {QStringLiteral("sectiune"), QStringLiteral("secțiune")},
        {QStringLiteral("sectiunea"), QStringLiteral("secțiunea")},
        {QStringLiteral("sectiuni"), QStringLiteral("secțiuni")},
        {QStringLiteral("optiune"), QStringLiteral("opțiune")},
        {QStringLiteral("optiunea"), QStringLiteral("opțiunea")},
        {QStringLiteral("optiuni"), QStringLiteral("opțiuni")},
        {QStringLiteral("situatie"), QStringLiteral("situație")},
        {QStringLiteral("situatia"), QStringLiteral("situația")},
        {QStringLiteral("situatii"), QStringLiteral("situații")},
        {QStringLiteral("relatie"), QStringLiteral("relație")},
        {QStringLiteral("relatia"), QStringLiteral("relația")},
        {QStringLiteral("relatii"), QStringLiteral("relații")},
        {QStringLiteral("organizatie"), QStringLiteral("organizație")},
        {QStringLiteral("organizatia"), QStringLiteral("organizația")},
        {QStringLiteral("institutie"), QStringLiteral("instituție")},
        {QStringLiteral("institutia"), QStringLiteral("instituția")},
        {QStringLiteral("institutii"), QStringLiteral("instituții")},
        {QStringLiteral("pozitie"), QStringLiteral("poziție")},
        {QStringLiteral("pozitia"), QStringLiteral("poziția")},
        {QStringLiteral("editie"), QStringLiteral("ediție")},
        {QStringLiteral("editia"), QStringLiteral("ediția")},
        {QStringLiteral("atentie"), QStringLiteral("atenție")},
        {QStringLiteral("intentie"), QStringLiteral("intenție")},
        {QStringLiteral("intentia"), QStringLiteral("intenția")},
        {QStringLiteral("selectie"), QStringLiteral("selecție")},
        {QStringLiteral("selectia"), QStringLiteral("selecția")},
        {QStringLiteral("protectie"), QStringLiteral("protecție")},
        {QStringLiteral("directie"), QStringLiteral("direcție")},
        {QStringLiteral("conditie"), QStringLiteral("condiție")},
        {QStringLiteral("conditii"), QStringLiteral("condiții")},
        {QStringLiteral("conditiile"), QStringLiteral("condițiile")},
        {QStringLiteral("prezentatie"), QStringLiteral("prezentație")},
        {QStringLiteral("prezentari"), QStringLiteral("prezentări")},
        {QStringLiteral("prezentare"), QStringLiteral("prezentare")},
        {QStringLiteral("notificare"), QStringLiteral("notificare")},
        {QStringLiteral("notificari"), QStringLiteral("notificări")},
        {QStringLiteral("configuratie"), QStringLiteral("configurație")},
        {QStringLiteral("configurare"), QStringLiteral("configurare")},
        {QStringLiteral("configurari"), QStringLiteral("configurări")},
        {QStringLiteral("formatie"), QStringLiteral("formație")},
        {QStringLiteral("educatie"), QStringLiteral("educație")},
        {QStringLiteral("administratie"), QStringLiteral("administrație")},
        {QStringLiteral("comunicatie"), QStringLiteral("comunicație")},
        {QStringLiteral("comunicatii"), QStringLiteral("comunicații")},
        {QStringLiteral("evaluare"), QStringLiteral("evaluare")},
        {QStringLiteral("evaluari"), QStringLiteral("evaluări")},
        {QStringLiteral("modificare"), QStringLiteral("modificare")},
        {QStringLiteral("modificari"), QStringLiteral("modificări")},
        {QStringLiteral("modificarile"), QStringLiteral("modificările")},
        {QStringLiteral("imbunatatire"), QStringLiteral("îmbunătățire")},
        {QStringLiteral("imbunatatiri"), QStringLiteral("îmbunătățiri")},
        {QStringLiteral("imbunatateste"), QStringLiteral("îmbunătățește")},
        {QStringLiteral("imbunatatit"), QStringLiteral("îmbunătățit")},
        {QStringLiteral("inregistrare"), QStringLiteral("înregistrare")},
        {QStringLiteral("inregistrari"), QStringLiteral("înregistrări")},
        {QStringLiteral("inlocuire"), QStringLiteral("înlocuire")},
        {QStringLiteral("inlocuieste"), QStringLiteral("înlocuiește")},
        {QStringLiteral("inceput"), QStringLiteral("început")},
        {QStringLiteral("incepe"), QStringLiteral("începe")},
        {QStringLiteral("intrebare"), QStringLiteral("întrebare")},
        {QStringLiteral("intrebari"), QStringLiteral("întrebări")},
        {QStringLiteral("inteleg"), QStringLiteral("înțeleg")},
        {QStringLiteral("intelege"), QStringLiteral("înțelege")},
        {QStringLiteral("intelegere"), QStringLiteral("înțelegere")},
        {QStringLiteral("intalnire"), QStringLiteral("întâlnire")},
        {QStringLiteral("intalniri"), QStringLiteral("întâlniri")},
        {QStringLiteral("intarziere"), QStringLiteral("întârziere")},
        {QStringLiteral("intocmit"), QStringLiteral("întocmit")},
        {QStringLiteral("intreprindere"), QStringLiteral("întreprindere")},
        {QStringLiteral("activitate"), QStringLiteral("activitate")},
        {QStringLiteral("activitati"), QStringLiteral("activități")},
        {QStringLiteral("calitate"), QStringLiteral("calitate")},
        {QStringLiteral("capacitate"), QStringLiteral("capacitate")},
        {QStringLiteral("capacitati"), QStringLiteral("capacități")},
        {QStringLiteral("prioritate"), QStringLiteral("prioritate")},
        {QStringLiteral("prioritati"), QStringLiteral("priorități")},
        {QStringLiteral("posibilitate"), QStringLiteral("posibilitate")},
        {QStringLiteral("posibilitati"), QStringLiteral("posibilități")},
        {QStringLiteral("responsabilitate"), QStringLiteral("responsabilitate")},
        {QStringLiteral("responsabilitati"), QStringLiteral("responsabilități")},
        {QStringLiteral("proprietate"), QStringLiteral("proprietate")},
        {QStringLiteral("proprietati"), QStringLiteral("proprietăți")},
        {QStringLiteral("securitate"), QStringLiteral("securitate")},
        {QStringLiteral("sanatate"), QStringLiteral("sănătate")},
        {QStringLiteral("societate"), QStringLiteral("societate")},
        {QStringLiteral("societatii"), QStringLiteral("societății")},
        {QStringLiteral("unitate"), QStringLiteral("unitate")},
        {QStringLiteral("unitati"), QStringLiteral("unități")},
        {QStringLiteral("necesitate"), QStringLiteral("necesitate")},
        {QStringLiteral("necesitati"), QStringLiteral("necesități")},
        {QStringLiteral("dificultate"), QStringLiteral("dificultate")},
        {QStringLiteral("dificultati"), QStringLiteral("dificultăți")},
        {QStringLiteral("comunitate"), QStringLiteral("comunitate")},
        {QStringLiteral("comunitatii"), QStringLiteral("comunității")},
        {QStringLiteral("eficienta"), QStringLiteral("eficiență")},
        {QStringLiteral("experienta"), QStringLiteral("experiență")},
        {QStringLiteral("evidenta"), QStringLiteral("evidență")},
        {QStringLiteral("cerinta"), QStringLiteral("cerință")},
        {QStringLiteral("cerinte"), QStringLiteral("cerințe")},
        {QStringLiteral("sedinta"), QStringLiteral("ședință")},
        {QStringLiteral("sedinte"), QStringLiteral("ședințe")},
        {QStringLiteral("scoala"), QStringLiteral("școală")},
        {QStringLiteral("scoli"), QStringLiteral("școli")},
        {QStringLiteral("stiinta"), QStringLiteral("știință")},
        {QStringLiteral("stire"), QStringLiteral("știre")},
        {QStringLiteral("stiri"), QStringLiteral("știri")},
        {QStringLiteral("si-a"), QStringLiteral("și-a")},
        {QStringLiteral("intr-o"), QStringLiteral("într-o")},
        {QStringLiteral("intr-un"), QStringLiteral("într-un")},
        {QStringLiteral("dintr-o"), QStringLiteral("dintr-o")},
        {QStringLiteral("dintr-un"), QStringLiteral("dintr-un")},
        // Cuvinte uzuale birou / documente / scrisori
        {QStringLiteral("buna"), QStringLiteral("bună")},
        {QStringLiteral("multumesc"), QStringLiteral("mulțumesc")},
        {QStringLiteral("multumim"), QStringLiteral("mulțumim")},
        {QStringLiteral("multumiri"), QStringLiteral("mulțumiri")},
        {QStringLiteral("cuprins"), QStringLiteral("cuprins")},
        {QStringLiteral("numar"), QStringLiteral("număr")},
        {QStringLiteral("numarul"), QStringLiteral("numărul")},
        {QStringLiteral("numere"), QStringLiteral("numere")},
        {QStringLiteral("fisier"), QStringLiteral("fișier")},
        {QStringLiteral("fisierul"), QStringLiteral("fișierul")},
        {QStringLiteral("fisiere"), QStringLiteral("fișiere")},
        {QStringLiteral("fisierele"), QStringLiteral("fișierele")},
        {QStringLiteral("continut"), QStringLiteral("conținut")},
        {QStringLiteral("continutul"), QStringLiteral("conținutul")},
        {QStringLiteral("rezultat"), QStringLiteral("rezultat")},
        {QStringLiteral("rezultate"), QStringLiteral("rezultate")},
        {QStringLiteral("concluzii"), QStringLiteral("concluzii")},
        {QStringLiteral("sarbatori"), QStringLiteral("sărbători")},
        {QStringLiteral("rasuns"), QStringLiteral("răspuns")},
        {QStringLiteral("raspuns"), QStringLiteral("răspuns")},
        {QStringLiteral("raspunsul"), QStringLiteral("răspunsul")},
        {QStringLiteral("raspund"), QStringLiteral("răspund")},
        {QStringLiteral("raspunde"), QStringLiteral("răspunde")},
        {QStringLiteral("hartie"), QStringLiteral("hârtie")},
        {QStringLiteral("hartia"), QStringLiteral("hârtia")},
        {QStringLiteral("masura"), QStringLiteral("măsură")},
        {QStringLiteral("masuri"), QStringLiteral("măsuri")},
        {QStringLiteral("valoare"), QStringLiteral("valoare")},
        {QStringLiteral("valoarea"), QStringLiteral("valoarea")},
        {QStringLiteral("vanzari"), QStringLiteral("vânzări")},
        {QStringLiteral("vanzare"), QStringLiteral("vânzare")},
        {QStringLiteral("cumparator"), QStringLiteral("cumpărător")},
        {QStringLiteral("cumparare"), QStringLiteral("cumpărare")},
        {QStringLiteral("platit"), QStringLiteral("plătit")},
        {QStringLiteral("plata"), QStringLiteral("plată")},
        {QStringLiteral("plati"), QStringLiteral("plăți")},
        {QStringLiteral("solicitam"), QStringLiteral("solicităm")},
        {QStringLiteral("rugam"), QStringLiteral("rugăm")},
        {QStringLiteral("rugaminte"), QStringLiteral("rugăminte")},
        {QStringLiteral("aproba"), QStringLiteral("aproba")},
        {QStringLiteral("aprobati"), QStringLiteral("aprobați")},
        {QStringLiteral("confirmam"), QStringLiteral("confirmăm")},
        {QStringLiteral("confirmati"), QStringLiteral("confirmați")},
        {QStringLiteral("trimiteti"), QStringLiteral("trimiteți")},
        {QStringLiteral("verificati"), QStringLiteral("verificați")},
        {QStringLiteral("atasat"), QStringLiteral("atașat")},
        {QStringLiteral("atasate"), QStringLiteral("atașate")},
        {QStringLiteral("atasam"), QStringLiteral("atașăm")},
        {QStringLiteral("semnatura"), QStringLiteral("semnătură")},
        {QStringLiteral("semnat"), QStringLiteral("semnat")},
        {QStringLiteral("subsemnatul"), QStringLiteral("subsemnatul")},
        {QStringLiteral("subsemnata"), QStringLiteral("subsemnata")},
        {QStringLiteral("domnule"), QStringLiteral("Domnule")},
        {QStringLiteral("doamna"), QStringLiteral("Doamnă")},
        {QStringLiteral("stimate"), QStringLiteral("Stimate")},
        {QStringLiteral("stimata"), QStringLiteral("Stimată")},
        {QStringLiteral("institutia"), QStringLiteral("instituția")},
        {QStringLiteral("primarie"), QStringLiteral("primărie")},
        {QStringLiteral("primaria"), QStringLiteral("primăria")},
        {QStringLiteral("strada"), QStringLiteral("strada")},
        {QStringLiteral("adresa"), QStringLiteral("adresă")},
        {QStringLiteral("cetatean"), QStringLiteral("cetățean")},
        {QStringLiteral("cetateni"), QStringLiteral("cetățeni")},
        {QStringLiteral("varsta"), QStringLiteral("vârstă")},
        {QStringLiteral("tarziu"), QStringLiteral("târziu")},
        {QStringLiteral("devreme"), QStringLiteral("devreme")},
        {QStringLiteral("aproape"), QStringLiteral("aproape")},
        {QStringLiteral("departe"), QStringLiteral("departe")},
        {QStringLiteral("impreuna"), QStringLiteral("împreună")},
        {QStringLiteral("ajutor"), QStringLiteral("ajutor")},
        {QStringLiteral("nevoie"), QStringLiteral("nevoie")},
        {QStringLiteral("important"), QStringLiteral("important")},
        {QStringLiteral("importanta"), QStringLiteral("importanță")},
        {QStringLiteral("evident"), QStringLiteral("evident")},
        {QStringLiteral("usor"), QStringLiteral("ușor")},
        {QStringLiteral("usoara"), QStringLiteral("ușoară")},
        {QStringLiteral("rapid"), QStringLiteral("rapid")},
        {QStringLiteral("rapida"), QStringLiteral("rapidă")},
        {QStringLiteral("complet"), QStringLiteral("complet")},
        {QStringLiteral("completa"), QStringLiteral("completă")},
        {QStringLiteral("corect"), QStringLiteral("corect")},
        {QStringLiteral("corecta"), QStringLiteral("corectă")},
        {QStringLiteral("gresit"), QStringLiteral("greșit")},
        {QStringLiteral("gresita"), QStringLiteral("greșită")},
        {QStringLiteral("greseala"), QStringLiteral("greșeală")},
        {QStringLiteral("greseli"), QStringLiteral("greșeli")},
        {QStringLiteral("gasesc"), QStringLiteral("găsesc")},
        {QStringLiteral("gaseste"), QStringLiteral("găsește")},
        {QStringLiteral("gasit"), QStringLiteral("găsit")},
        {QStringLiteral("pastrat"), QStringLiteral("păstrat")},
        {QStringLiteral("pastreaza"), QStringLiteral("păstrează")},
        {QStringLiteral("pregatit"), QStringLiteral("pregătit")},
        {QStringLiteral("pregatire"), QStringLiteral("pregătire")},
        {QStringLiteral("realizat"), QStringLiteral("realizat")},
        {QStringLiteral("utilizare"), QStringLiteral("utilizare")},
        {QStringLiteral("utilizator"), QStringLiteral("utilizator")},
        {QStringLiteral("utilizatori"), QStringLiteral("utilizatori")},
        {QStringLiteral("cuvant"), QStringLiteral("cuvânt")},
        {QStringLiteral("cuvinte"), QStringLiteral("cuvinte")},
        {QStringLiteral("propozitie"), QStringLiteral("propoziție")},
        {QStringLiteral("propozitii"), QStringLiteral("propoziții")},
        {QStringLiteral("analiza"), QStringLiteral("analiză")},
        {QStringLiteral("analize"), QStringLiteral("analize")},
        {QStringLiteral("sinteza"), QStringLiteral("sinteză")},
        {QStringLiteral("diferenta"), QStringLiteral("diferență")},
        {QStringLiteral("diferente"), QStringLiteral("diferențe")},
        {QStringLiteral("referinta"), QStringLiteral("referință")},
        {QStringLiteral("referinte"), QStringLiteral("referințe")},
        {QStringLiteral("prezenta"), QStringLiteral("prezență")},
        {QStringLiteral("absenta"), QStringLiteral("absență")},
        {QStringLiteral("performanta"), QStringLiteral("performanță")},
        {QStringLiteral("performante"), QStringLiteral("performanțe")},
        {QStringLiteral("competenta"), QStringLiteral("competență")},
        {QStringLiteral("competente"), QStringLiteral("competențe")},
        {QStringLiteral("tendinta"), QStringLiteral("tendință")},
        {QStringLiteral("tendinte"), QStringLiteral("tendințe")},
        {QStringLiteral("siguranta"), QStringLiteral("siguranță")},
        {QStringLiteral("transparenta"), QStringLiteral("transparență")},
        {QStringLiteral("conducere"), QStringLiteral("conducere")},
        {QStringLiteral("manager"), QStringLiteral("manager")},
        {QStringLiteral("echipa"), QStringLiteral("echipă")},
        {QStringLiteral("echipe"), QStringLiteral("echipe")},
        {QStringLiteral("firma"), QStringLiteral("firmă")},
        {QStringLiteral("firme"), QStringLiteral("firme")},
        {QStringLiteral("tara"), QStringLiteral("țară")},
        {QStringLiteral("tari"), QStringLiteral("țări")},
        {QStringLiteral("oras"), QStringLiteral("oraș")},
        {QStringLiteral("orase"), QStringLiteral("orașe")},
        {QStringLiteral("judet"), QStringLiteral("județ")},
        {QStringLiteral("judetul"), QStringLiteral("județul")},
        {QStringLiteral("viata"), QStringLiteral("viață")},
        {QStringLiteral("munca"), QStringLiteral("muncă")},
        {QStringLiteral("timp"), QStringLiteral("timp")},
        {QStringLiteral("zi"), QStringLiteral("zi")},
        {QStringLiteral("zile"), QStringLiteral("zile")},
        {QStringLiteral("sanatos"), QStringLiteral("sănătos")},
        {QStringLiteral("fericit"), QStringLiteral("fericit")},
        {QStringLiteral("frumos"), QStringLiteral("frumos")},
        {QStringLiteral("frumoasa"), QStringLiteral("frumoasă")},
        {QStringLiteral("noua"), QStringLiteral("nouă")},
        {QStringLiteral("primul"), QStringLiteral("primul")},
        {QStringLiteral("ultimul"), QStringLiteral("ultimul")},
        {QStringLiteral("ultima"), QStringLiteral("ultima")},
        {QStringLiteral("stiu"), QStringLiteral("știu")},
        {QStringLiteral("stie"), QStringLiteral("știe")},
        {QStringLiteral("stiti"), QStringLiteral("știți")},
        {QStringLiteral("puteti"), QStringLiteral("puteți")},
        {QStringLiteral("aveti"), QStringLiteral("aveți")},
        {QStringLiteral("sunteti"), QStringLiteral("sunteți")},
        {QStringLiteral("faceti"), QStringLiteral("faceți")},
        {QStringLiteral("doriti"), QStringLiteral("doriți")},
        {QStringLiteral("vedeti"), QStringLiteral("vedeți")},
        {QStringLiteral("gasiti"), QStringLiteral("găsiți")},
        {QStringLiteral("folositi"), QStringLiteral("folosiți")},
        {QStringLiteral("alegeti"), QStringLiteral("alegeți")},
        {QStringLiteral("scrie"), QStringLiteral("scrie")},
        {QStringLiteral("scrieti"), QStringLiteral("scrieți")},
        {QStringLiteral("deschideti"), QStringLiteral("deschideți")},
        {QStringLiteral("salvati"), QStringLiteral("salvați")},
        {QStringLiteral("exportati"), QStringLiteral("exportați")},
        {QStringLiteral("inserati"), QStringLiteral("inserați")},
        {QStringLiteral("astept"), QStringLiteral("aștept")},
        {QStringLiteral("asteptam"), QStringLiteral("așteptăm")},
        {QStringLiteral("asteptare"), QStringLiteral("așteptare")},
        {QStringLiteral("arata"), QStringLiteral("arată")},
        {QStringLiteral("ofera"), QStringLiteral("oferă")},
        {QStringLiteral("ramane"), QStringLiteral("rămâne")},
        {QStringLiteral("raman"), QStringLiteral("rămân")},
        {QStringLiteral("devenit"), QStringLiteral("devenit")},
        {QStringLiteral("aparut"), QStringLiteral("apărut")},
        {QStringLiteral("aparitie"), QStringLiteral("apariție")},
        {QStringLiteral("hotarare"), QStringLiteral("hotărâre")},
        {QStringLiteral("hotarari"), QStringLiteral("hotărâri")},
        {QStringLiteral("masina"), QStringLiteral("mașină")},
        {QStringLiteral("masini"), QStringLiteral("mașini")},
        {QStringLiteral("usa"), QStringLiteral("ușă")},
        {QStringLiteral("coada"), QStringLiteral("coadă")},
        {QStringLiteral("sarac"), QStringLiteral("sărac")},
        {QStringLiteral("taram"), QStringLiteral("tărâm")},
        {QStringLiteral("sarpe"), QStringLiteral("șarpe")},
        {QStringLiteral("tinta"), QStringLiteral("țintă")},
        {QStringLiteral("tinte"), QStringLiteral("ținte")},
        {QStringLiteral("pret"), QStringLiteral("preț")},
        {QStringLiteral("preturi"), QStringLiteral("prețuri")},
        {QStringLiteral("pretul"), QStringLiteral("prețul")},
        {QStringLiteral("sanatosi"), QStringLiteral("sănătoși")},
        {QStringLiteral("roman"), QStringLiteral("român")},
        {QStringLiteral("romani"), QStringLiteral("români")},
        {QStringLiteral("romanii"), QStringLiteral("românii")},
        {QStringLiteral("straine"), QStringLiteral("străine")},
        {QStringLiteral("strainatate"), QStringLiteral("străinătate")},
        {QStringLiteral("legislatie"), QStringLiteral("legislație")},
        {QStringLiteral("autoritate"), QStringLiteral("autoritate")},
        {QStringLiteral("autoritati"), QStringLiteral("autorități")},
        {QStringLiteral("recomandari"), QStringLiteral("recomandări")},
        {QStringLiteral("observatii"), QStringLiteral("observații")},
        {QStringLiteral("conclusii"), QStringLiteral("concluzii")},
        {QStringLiteral("instructiuni"), QStringLiteral("instrucțiuni")},
        {QStringLiteral("restrictii"), QStringLiteral("restricții")},
        {QStringLiteral("tranzactie"), QStringLiteral("tranzacție")},
        {QStringLiteral("tranzactii"), QStringLiteral("tranzacții")},
        {QStringLiteral("facturi"), QStringLiteral("facturi")},
        {QStringLiteral("chitanta"), QStringLiteral("chitanță")},
        {QStringLiteral("garantie"), QStringLiteral("garanție")},
        {QStringLiteral("garantii"), QStringLiteral("garanții")},
        {QStringLiteral("licitatie"), QStringLiteral("licitație")},
        {QStringLiteral("declaratie"), QStringLiteral("declarație")},
        {QStringLiteral("declaratii"), QStringLiteral("declarații")},
        {QStringLiteral("adeverinta"), QStringLiteral("adeverință")},
        {QStringLiteral("adunare"), QStringLiteral("adunare")},
        {QStringLiteral("propunere"), QStringLiteral("propunere")},
        {QStringLiteral("propuneri"), QStringLiteral("propuneri")},
        {QStringLiteral("sarcina"), QStringLiteral("sarcină")},
        {QStringLiteral("sarcini"), QStringLiteral("sarcini")},
        {QStringLiteral("etapa"), QStringLiteral("etapă")},
        {QStringLiteral("etape"), QStringLiteral("etape")},
        {QStringLiteral("problema"), QStringLiteral("problemă")},
        {QStringLiteral("probleme"), QStringLiteral("probleme")},
        {QStringLiteral("tema"), QStringLiteral("temă")},
        {QStringLiteral("teme"), QStringLiteral("teme")},
        {QStringLiteral("forma"), QStringLiteral("formă")},
        {QStringLiteral("forme"), QStringLiteral("forme")},
        {QStringLiteral("nota"), QStringLiteral("notă")},
        {QStringLiteral("note"), QStringLiteral("note")},
        {QStringLiteral("lista"), QStringLiteral("listă")},
        {QStringLiteral("liste"), QStringLiteral("liste")},
        {QStringLiteral("baza"), QStringLiteral("bază")},
        {QStringLiteral("baze"), QStringLiteral("baze")},
        {QStringLiteral("linia"), QStringLiteral("linia")},
        {QStringLiteral("regula"), QStringLiteral("regulă")},
        {QStringLiteral("reguli"), QStringLiteral("reguli")},
        {QStringLiteral("schimbare"), QStringLiteral("schimbare")},
        {QStringLiteral("schimbari"), QStringLiteral("schimbări")},
        {QStringLiteral("dezvoltare"), QStringLiteral("dezvoltare")},
        {QStringLiteral("cercetare"), QStringLiteral("cercetare")},
        {QStringLiteral("cercetari"), QStringLiteral("cercetări")},
        {QStringLiteral("lucrare"), QStringLiteral("lucrare")},
        {QStringLiteral("lucrari"), QStringLiteral("lucrări")},
        {QStringLiteral("scrisoare"), QStringLiteral("scrisoare")},
        {QStringLiteral("scrisori"), QStringLiteral("scrisori")},
        {QStringLiteral("contract"), QStringLiteral("contract")},
        {QStringLiteral("raport"), QStringLiteral("raport")},
        {QStringLiteral("proces-verbal"), QStringLiteral("proces-verbal")},
        {QStringLiteral("aceasta"), QStringLiteral("această")},
        {QStringLiteral("acesta"), QStringLiteral("acesta")},
        {QStringLiteral("aceia"), QStringLiteral("aceia")},
        {QStringLiteral("acestea"), QStringLiteral("acestea")},
        {QStringLiteral("acestia"), QStringLiteral("aceștia")},
        {QStringLiteral("nostru"), QStringLiteral("nostru")},
        {QStringLiteral("noastra"), QStringLiteral("noastră")},
        {QStringLiteral("vostru"), QStringLiteral("vostru")},
        {QStringLiteral("voastra"), QStringLiteral("voastră")},
        {QStringLiteral("toti"), QStringLiteral("toți")},
        {QStringLiteral("multi"), QStringLiteral("mulți")},
        {QStringLiteral("multe"), QStringLiteral("multe")},
        {QStringLiteral("putin"), QStringLiteral("puțin")},
        {QStringLiteral("putina"), QStringLiteral("puțină")},
        {QStringLiteral("putini"), QStringLiteral("puțini")},
        {QStringLiteral("putine"), QStringLiteral("puține")},
        {QStringLiteral("nicio"), QStringLiteral("nicio")},
        {QStringLiteral("niciun"), QStringLiteral("niciun")},
    };
    return map;
}

const QHash<QString, QString> &SpellChecker::commonTyposMap() {
    static const QHash<QString, QString> map = {
        // Erori uzuale română
        {QStringLiteral("salutra"), QStringLiteral("salutare")},
        {QStringLiteral("tehnicc"), QStringLiteral("tehnic")},
        {QStringLiteral("recomandd"), QStringLiteral("recomand")},
        {QStringLiteral("aplicatei"), QStringLiteral("aplicației")},
        {QStringLiteral("documentulul"), QStringLiteral("documentului")},
        {QStringLiteral("conclusii"), QStringLiteral("concluzii")},
        {QStringLiteral("rasuns"), QStringLiteral("răspuns")},
        {QStringLiteral("definitv"), QStringLiteral("definitiv")},
        {QStringLiteral("importnat"), QStringLiteral("important")},
        {QStringLiteral("pentu"), QStringLiteral("pentru")},
        {QStringLiteral("pt"), QStringLiteral("pentru")},
        {QStringLiteral("dak"), QStringLiteral("dacă")},
        {QStringLiteral("care-i"), QStringLiteral("care este")},
        {QStringLiteral("m-am"), QStringLiteral("m-am")},
        {QStringLiteral("vre-o"), QStringLiteral("vreo")},
        {QStringLiteral("vre-un"), QStringLiteral("vreun")},
        {QStringLiteral("nicioadata"), QStringLiteral("niciodată")},
        {QStringLiteral("binenteles"), QStringLiteral("bineînțeles")},
        {QStringLiteral("bineinteles"), QStringLiteral("bineînțeles")},
        {QStringLiteral("adevarat"), QStringLiteral("adevărat")},
        {QStringLiteral("adevar"), QStringLiteral("adevăr")},
        {QStringLiteral("celalalt"), QStringLiteral("celălalt")},
        {QStringLiteral("cealalta"), QStringLiteral("cealaltă")},
        {QStringLiteral("succesuri"), QStringLiteral("succese")},
        {QStringLiteral("servici"), QStringLiteral("servicii")},
        {QStringLiteral("membrii"), QStringLiteral("membri")},
        {QStringLiteral("aprobatt"), QStringLiteral("aprobat")},
        {QStringLiteral("proiectull"), QStringLiteral("proiectul")},
        // Erori uzuale engleză
        {QStringLiteral("teh"), QStringLiteral("the")},
        {QStringLiteral("adn"), QStringLiteral("and")},
        {QStringLiteral("recieve"), QStringLiteral("receive")},
        {QStringLiteral("seperate"), QStringLiteral("separate")},
        {QStringLiteral("definately"), QStringLiteral("definitely")},
        {QStringLiteral("occured"), QStringLiteral("occurred")},
        {QStringLiteral("accomodate"), QStringLiteral("accommodate")},
        {QStringLiteral("acheive"), QStringLiteral("achieve")},
        {QStringLiteral("beleive"), QStringLiteral("believe")},
        {QStringLiteral("calender"), QStringLiteral("calendar")},
        {QStringLiteral("commitee"), QStringLiteral("committee")},
        {QStringLiteral("documnet"), QStringLiteral("document")},
        {QStringLiteral("enviroment"), QStringLiteral("environment")},
        {QStringLiteral("explaination"), QStringLiteral("explanation")},
        {QStringLiteral("goverment"), QStringLiteral("government")},
        {QStringLiteral("immediatly"), QStringLiteral("immediately")},
        {QStringLiteral("independant"), QStringLiteral("independent")},
        {QStringLiteral("langauge"), QStringLiteral("language")},
        {QStringLiteral("maintenence"), QStringLiteral("maintenance")},
        {QStringLiteral("neccessary"), QStringLiteral("necessary")},
        {QStringLiteral("noticable"), QStringLiteral("noticeable")},
        {QStringLiteral("persistant"), QStringLiteral("persistent")},
        {QStringLiteral("priviledge"), QStringLiteral("privilege")},
        {QStringLiteral("publically"), QStringLiteral("publicly")},
        {QStringLiteral("recomend"), QStringLiteral("recommend")},
        {QStringLiteral("refered"), QStringLiteral("referred")},
        {QStringLiteral("succesful"), QStringLiteral("successful")},
        {QStringLiteral("suprise"), QStringLiteral("surprise")},
        {QStringLiteral("tommorow"), QStringLiteral("tomorrow")},
        {QStringLiteral("untill"), QStringLiteral("until")},
        {QStringLiteral("writting"), QStringLiteral("writing")},
    };
    return map;
}

SpellChecker::SpellChecker() {
    loadHunspellDictionaries();
    loadUserDictionary();
}

SpellChecker::~SpellChecker() {
    delete m_hunspellRo;
    delete m_hunspellEn;
}

void SpellChecker::loadHunspellDictionaries() {
    m_hunspellRo = tryLoadHunspell({QStringLiteral("ro_RO"), QStringLiteral("ro")});
    m_hunspellEn = tryLoadHunspell({QStringLiteral("en_US"), QStringLiteral("en_GB"), QStringLiteral("en")});
}

QString SpellChecker::userDictPath() const {
    const QString cfg = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(cfg);
    return cfg + QStringLiteral("/user_dictionary.txt");
}

void SpellChecker::loadUserDictionary() {
    QFile f(userDictPath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    QTextStream in(&f);
    while (!in.atEnd()) {
        const QString w = in.readLine().trimmed().toLower();
        if (!w.isEmpty())
            m_userWords.insert(w);
    }
}

void SpellChecker::saveUserDictionary() const {
    QFile f(userDictPath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        return;
    QTextStream out(&f);
    for (const QString &w : m_userWords) {
        out << w << '\n';
    }
}

void SpellChecker::addUserWord(const QString &word) {
    const QString w = word.trimmed().toLower();
    if (w.isEmpty()) return;
    m_userWords.insert(w);
    saveUserDictionary();
}

bool SpellChecker::isUserWord(const QString &word) const {
    return m_userWords.contains(word.trimmed().toLower());
}

QStringList SpellChecker::userWords() const {
    QStringList list = m_userWords.values();
    list.sort();
    return list;
}

QString SpellChecker::engineStatusRo() const {
    if (m_hunspellRo)
        return QStringLiteral("Hunspell RO + dicționar offline");
    return QStringLiteral("Dicționar offline RO/EN integrat");
}

QString SpellChecker::engineStatusEn() const {
    if (m_hunspellRo || m_hunspellEn)
        return QStringLiteral("Hunspell + built-in offline dictionary");
    return QStringLiteral("Built-in offline RO/EN dictionary");
}

QString SpellChecker::preserveCase(const QString &source, const QString &target) {
    if (source.isEmpty() || target.isEmpty())
        return target;
    if (source == source.toUpper() && source.size() > 1)
        return target.toUpper();
    if (source[0].isUpper())
        return target[0].toUpper() + target.mid(1);
    return target;
}

bool SpellChecker::looksRomanian(const QString &text) const {
    static const QString diac = QStringLiteral("ăâîșțĂÂÎȘȚşţŞŢ");
    int roHits = 0;
    for (QChar c : text) {
        if (diac.contains(c))
            roHits += 3;
    }
    static const QRegularExpression roWords(
        QStringLiteral(R"(\b(si|și|in|în|pentru|care|este|sunt|acest|aceasta|această|romania|românia|document|proiect|aplicatie|aplicație|pentru|din|sau|cu|la|pe)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression enWords(
        QStringLiteral(R"(\b(the|and|that|with|from|this|have|will|would|could|should|document|project|your|their|about|there|which)\b)"),
        QRegularExpression::CaseInsensitiveOption);
    auto rit = roWords.globalMatch(text);
    while (rit.hasNext()) { rit.next(); ++roHits; }
    int enHits = 0;
    auto eit = enWords.globalMatch(text);
    while (eit.hasNext()) { eit.next(); ++enHits; }
    return roHits >= enHits;
}

QVector<SpellIssue> SpellChecker::checkText(const QString &text, bool assumeRomanian) const {
    QVector<SpellIssue> issues;
    if (!m_enabled || text.isEmpty())
        return issues;

    // 1. Spații duble (ignorăm indentarea la începutul liniei)
    static const QRegularExpression dblSpaceRe(QStringLiteral(R"((?<=\S) {2,}(?=\S))"));
    auto sit = dblSpaceRe.globalMatch(text);
    while (sit.hasNext()) {
        const auto m = sit.next();
        SpellIssue iss;
        iss.kind = SpellIssueKind::DoubleSpace;
        iss.start = m.capturedStart();
        iss.length = m.capturedLength();
        iss.original = m.captured();
        iss.suggestions << QStringLiteral(" ");
        iss.reasonRo = QStringLiteral("Spațiu dublu");
        iss.reasonEn = QStringLiteral("Double space");
        issues.push_back(iss);
    }

    // 2. Cuvinte & verificare ortografie/diacritice/repetiții
    static const QRegularExpression wordRe(QStringLiteral(R"(\b([\p{L}]+(?:-[\p{L}]+)?)\b)"));
    const auto &diacMap = roDiacriticsMap();
    const auto &typoMap = commonTyposMap();

    QString prevLower;
    int prevEnd = -1;

    auto wit = wordRe.globalMatch(text);
    while (wit.hasNext()) {
        const auto m = wit.next();
        const QString word = m.captured(1);
        const int pos = m.capturedStart(1);
        const int len = m.capturedLength(1);
        const QString lower = word.toLower();

        if (word.size() < 2) {
            prevLower.clear();
            prevEnd = pos + len;
            continue;
        }

        // Cuvinte consecutive repetate (ex. "este este")
        if (lower == prevLower && prevEnd >= 0) {
            const QString between = text.mid(prevEnd, pos - prevEnd);
            if (!between.contains(QLatin1Char('.')) && !between.contains(QLatin1Char('!')) &&
                !between.contains(QLatin1Char('?')) && !between.contains(QLatin1Char('\n')) &&
                between.trimmed().isEmpty()) {
                SpellIssue iss;
                iss.kind = SpellIssueKind::RepeatedWord;
                iss.start = pos;
                iss.length = len;
                iss.original = word;
                iss.suggestions << QString(); // șterge duplicatul
                iss.reasonRo = QStringLiteral("Cuvânt repetat");
                iss.reasonEn = QStringLiteral("Repeated word");
                issues.push_back(iss);
                prevEnd = pos + len;
                continue;
            }
        }
        prevLower = lower;
        prevEnd = pos + len;

        if (isUserWord(lower))
            continue;

        // Ignoră acronime sau cuvinte cu cifre
        if (word == word.toUpper() && word.size() <= 5)
            continue;

        // 2a. Greșeli frecvente (RO/EN)
        if (typoMap.contains(lower)) {
            const QString fix = typoMap.value(lower);
            if (fix.toLower() != lower) {
                SpellIssue iss;
                iss.kind = SpellIssueKind::Misspelled;
                iss.start = pos;
                iss.length = len;
                iss.original = word;
                iss.suggestions << preserveCase(word, fix);
                iss.reasonRo = QStringLiteral("Posibilă greșeală de scriere");
                iss.reasonEn = QStringLiteral("Possible spelling error");
                issues.push_back(iss);
                continue;
            }
        }

        // 2b. Diacritice lipsă în română
        if (assumeRomanian && diacMap.contains(lower)) {
            const QString fix = diacMap.value(lower);
            // Evită semnalarea falsă dacă textul exact corespunde (ex. "Romania" -> "România")
            if (fix != word && fix.toLower() != lower) {
                SpellIssue iss;
                iss.kind = SpellIssueKind::Diacritic;
                iss.start = pos;
                iss.length = len;
                iss.original = word;
                // Păstrează majuscula pentru nume proprii din dicționar
                const QString suggested = fix[0].isUpper() ? fix : preserveCase(word, fix);
                iss.suggestions << suggested;
                iss.reasonRo = QStringLiteral("Diacritică lipsă");
                iss.reasonEn = QStringLiteral("Missing Romanian diacritic");
                issues.push_back(iss);
                continue;
            }
        }

        // 2c. Hunspell dacă este disponibil
        Hunspell *h = assumeRomanian ? m_hunspellRo : m_hunspellEn;
        if (h) {
            const std::string utf8 = word.toUtf8().toStdString();
            if (!h->spell(utf8)) {
                SpellIssue iss;
                iss.kind = SpellIssueKind::Misspelled;
                iss.start = pos;
                iss.length = len;
                iss.original = word;
                const auto sugg = h->suggest(utf8);
                int added = 0;
                for (const auto &s : sugg) {
                    iss.suggestions << QString::fromUtf8(s.c_str());
                    if (++added >= 6) break;
                }
                iss.reasonRo = QStringLiteral("Cuvânt necunoscut");
                iss.reasonEn = QStringLiteral("Unknown word");
                issues.push_back(iss);
            }
        }
    }

    return issues;
}

QStringList SpellChecker::suggestionsForWord(const QString &word, bool assumeRomanian) const {
    QStringList out;
    const QString lower = word.toLower();
    if (commonTyposMap().contains(lower)) {
        const QString fix = commonTyposMap().value(lower);
        out << preserveCase(word, fix);
    }
    if (assumeRomanian && roDiacriticsMap().contains(lower)) {
        const QString fix = roDiacriticsMap().value(lower);
        if (fix.toLower() != lower) {
            const QString sug = fix[0].isUpper() ? fix : preserveCase(word, fix);
            if (!out.contains(sug))
                out << sug;
        }
    }
    Hunspell *h = assumeRomanian ? m_hunspellRo : m_hunspellEn;
    if (h) {
        const auto sugg = h->suggest(word.toUtf8().toStdString());
        for (const auto &s : sugg) {
            const QString qs = QString::fromUtf8(s.c_str());
            if (!out.contains(qs))
                out << qs;
            if (out.size() >= 8) break;
        }
    }
    return out;
}

SpellHighlighter::SpellHighlighter(QTextDocument *parent, SpellChecker *checker)
    : QSyntaxHighlighter(parent), m_checker(checker) {
    m_errorFmt.setUnderlineStyle(QTextCharFormat::WaveUnderline);
    m_errorFmt.setUnderlineColor(QColor(QStringLiteral("#EF4444")));

    m_diacriticFmt.setUnderlineStyle(QTextCharFormat::WaveUnderline);
    m_diacriticFmt.setUnderlineColor(QColor(QStringLiteral("#F59E0B")));

    m_spacingFmt.setUnderlineStyle(QTextCharFormat::SpellCheckUnderline);
    m_spacingFmt.setUnderlineColor(QColor(QStringLiteral("#4F8CFF")));
}

void SpellHighlighter::setEnabled(bool enabled) {
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    rehighlight();
}

void SpellHighlighter::setRomanianMode(bool isRo) {
    if (m_romanianMode == isRo) return;
    m_romanianMode = isRo;
    rehighlight();
}

void SpellHighlighter::highlightBlock(const QString &text) {
    if (!m_enabled || !m_checker || !m_checker->isEnabled())
        return;

    const auto issues = m_checker->checkText(text, m_romanianMode);
    for (const auto &iss : issues) {
        if (iss.kind == SpellIssueKind::Misspelled || iss.kind == SpellIssueKind::RepeatedWord) {
            setFormat(iss.start, iss.length, m_errorFmt);
        } else if (iss.kind == SpellIssueKind::Diacritic) {
            setFormat(iss.start, iss.length, m_diacriticFmt);
        } else {
            setFormat(iss.start, iss.length, m_spacingFmt);
        }
    }
}

int SpellHighlighter::countAllIssues(const QTextDocument *doc) const {
    if (!m_enabled || !m_checker || !m_checker->isEnabled() || !doc)
        return 0;
    int total = 0;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        total += m_checker->checkText(b.text(), m_romanianMode).size();
    }
    return total;
}

} // namespace omaword
