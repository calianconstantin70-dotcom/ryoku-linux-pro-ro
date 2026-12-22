// Traducere completă în limba română pentru RyoManager (/usr/bin/ryomanager, Qt6 Quick / Lithic).
#define _GNU_SOURCE
#include <dlfcn.h>
#include <mutex>
#include <string>
#include <unordered_map>
#include <cstdlib>
#include <QString>

static thread_local bool g_in_hook = false;

static const std::unordered_map<std::string, const char *> &exact_map()
{
    static const std::unordered_map<std::string, const char *> m = {
        {"Search", "Găsește"},
        {"Clear search", "Golește găsirea"},
        {"SYSTEM", "SISTEM"},
        {"01 SYSTEM", "01 SISTEM"},
        {"01  SYSTEM", "01  SISTEM"},
        {"ACTIVITY", "ACTIVITATE"},
        {"02 ACTIVITY", "02 ACTIVITATE"},
        {"02  ACTIVITY", "02  ACTIVITATE"},
        {"MANAGEMENT", "ADMINISTRARE"},
        {"03 MANAGEMENT", "03 ADMINISTRARE"},
        {"03  MANAGEMENT", "03  ADMINISTRARE"},
        {"Overview", "Prezentare generală"},
        {"Performance", "Performanță"},
        {"History", "Istoric"},
        {"Processes", "Procese"},
        {"Connections", "Conexiuni"},
        {"Open files", "Fișiere deschise"},
        {"Services", "Servicii"},
        {"Startup", "Pornire"},
        {"Storage", "Stocare"},
        {"STORAGE", "STOCARE"},
        {"Drives", "Unități"},
        {"Folders", "Foldere"},
        {"Installed apps", "Programe instalate"},
        {"Installed app", "Program instalat"},
        {"App", "Program"},
        {"Apps", "Programe"},
        {"App files", "Fișiere programe"},
        {"Your data", "Datele tale"},
        {"Cache", "Cache"},
        {"Power", "Energie"},
        {"About", "Despre"},
        {"Refresh", "Reîmprospătare"},
        {"Refresh readings", "Reîmprospătare date"},
        {"Find an installed app", "Găsește un program instalat"},
        {"All", "Toate"},
        {"Updates", "Actualizări"},
        {"Update", "Actualizează"},
        {"Update ready", "Actualizare pregătită"},
        {"Check for updates", "Găsește actualizări"},
        {"Checking for updates…", "Se verifică actualizările…"},
        {"Checking", "Se verifică"},
        {"Largest first", "Cele mai mari primele"},
        {"A to Z", "De la A la Z"},
        {"Group by size", "Grupează după mărime"},
        {"Clear cache", "Curăță cache"},
        {"Remove", "Elimină"},
        {"1 GiB or more", "1 GiB sau mai mult"},
        {"100 MiB to 1 GiB", "100 MiB până la 1 GiB"},
        {"10 MiB to 100 MiB", "10 MiB până la 100 MiB"},
        {"Under 10 MiB", "Sub 10 MiB"},
        {"Unknown size", "Mărime necunoscută"},
        {"Size unknown", "Mărime necunoscută"},
        {"Nothing here yet", "Nimic aici încă"},
        {"Reading drives…", "Se citesc unitățile…"},
        {"Reading history…", "Se citește istoricul…"},
        {"No drives found.", "Nu s-au găsit unități."},
        {"Drives unavailable", "Unități indisponibile"},
        {"Memory", "Memorie"},
        {"Physical memory", "Memorie fizică"},
        {"Overall utilization", "Utilizare totală"},
        {"Logical processors", "Procesoare logice"},
        {"CPU caches", "Cache CPU"},
        {"Graphics clock", "Frecvență grafică"},
        {"Memory clock", "Frecvență memorie"},
        {"GPU memory", "Memorie GPU"},
        {"Performance state", "Stare performanță"},
        {"Package power", "Putere pachet"},
        {"Battery draw", "Consum baterie"},
        {"Battery health", "Sănătate baterie"},
        {"Time remaining", "Timp rămas"},
        {"Temperature", "Temperatură"},
        {"Temperature sensors", "Senzori temperatură"},
        {"Thermals", "Temperaturi"},
        {"Governor", "Guvernator"},
        {"Driver", "Driver"},
        {"Vendor", "Producător"},
        {"Encoder", "Codificator"},
        {"Decoder", "Decodificator"},
        {"Swap cache", "Cache swap"},
        {"Not configured", "Neconfigurat"},
        {"Mounted volumes", "Volume montate"},
        {"Unnamed volume", "Volum fără nume"},
        {"No file system", "Fără sistem de fișiere"},
        {"Part of Ryoku", "Parte din Ryoku"},
        {"Part of a larger volume", "Parte dintr-un volum mai mare"},
        {"Managed outside RyoManager", "Administrat în afara RyoManager"},
        {"Manage recording", "Administrează înregistrarea"},
        {"History and privacy", "Istoric și confidențialitate"},
        {"Local history", "Istoric local"},
        {"Inspect hour", "Inspectează ora"},
        {"Inspect recorded time", "Inspectează timpul înregistrat"},
        {"Choose an hour to inspect its peak.", "Alege o oră pentru a vedea vârful."},
        {"No readings for this metric in this period.", "Nu există măsurători pentru acest indicator în această perioadă."},
        {"Cancel", "Anulează"},
        {"Confirm", "Confirmă"},
        {"Save", "Salvează"},
        {"Close", "Închide"},
        {"Close RyoManager", "Închide RyoManager"},
        {"Open Settings", "Deschide Setările"},
        {"License", "Licență"},
        {"Ryoku commands", "Comenzi Ryoku"},
        {"Ryoku repository", "Depozit Ryoku"},
        {"RyoManager updates", "Actualizări RyoManager"},
        {"System updates", "Actualizări sistem"},
        {"Installed package", "Pachet instalat"},
        {"The installed package is up to date.", "Pachetul instalat este la zi."},
        {"Close New menu", "Închide meniul Nou"},
        {"New", "Nou"},
        {"Choose a file", "Alege un fișier"},
        {"Choose a folder", "Alege un folder"},
        {"Command copied", "Comandă copiată"},
        {"Command", "Comandă"},
        {"Status", "Stare"},
        {"Active time", "Timp activ"},
        {"Response time", "Timp răspuns"},
        {"Total read", "Total citit"},
        {"Total written", "Total scris"},
        {"Total received", "Total primit"},
        {"Total sent", "Total trimis"},
        {"Read operations", "Operații citire"},
        {"Write operations", "Operații scriere"},
        {"Virtual networks", "Rețele virtuale"},
        {"Interface", "Interfață"},
        {"Link speed", "Viteză legătură"},
        {"Maximum speed", "Viteză maximă"},
        {"Idle", "Inactiv"},
        {"Paused", "În pauză"},
        {"Failed", "Eșuat"},
        {"Running", "Rulează"},
        {"Enabled", "Activat"},
        {"Disabled", "Dezactivat"},
        {"Any computer (exFAT)", "Orice calculator (exFAT)"},
        {"Older devices (FAT32)", "Dispozitive vechi (FAT32)"},
        {"Windows (NTFS)", "Windows (NTFS)"},
        {"Linux (ext4)", "Linux (ext4)"},
        {"Linux with snapshots (Btrfs)", "Linux cu instantanee (Btrfs)"},
        {"Linux, flash storage (F2FS)", "Linux, memorie flash (F2FS)"},
        {"Linux, large files (XFS)", "Linux, fișiere mari (XFS)"},
        {"Available", "Disponibil"},
        {"Free", "Liber"},
        {"Energy", "Energie"},
        {"AC power", "Alimentare priză"},
        {"Battery", "Baterie"},
        {"Manage updates for the whole desktop.", "Administrează actualizările pentru întregul desktop."},
        {"Manage what this computer runs, stores and connects to.", "Administrează ce rulează, stochează și conectează acest calculator."},
        {"Use Super+K to find RyoManager commands. Reports omit file paths, window titles and command lines.", "Apasă Super+K pentru comenzile RyoManager. Rapoartele omit căile de fișiere, titlurile și liniile de comandă."},
    };
    return m;
}

static bool replace_all(std::string &s, const char *from, const char *to)
{
    std::string f(from);
    if (f.empty()) return false;
    bool changed = false;
    size_t pos = 0;
    while ((pos = s.find(f, pos)) != std::string::npos) {
        s.replace(pos, f.size(), to);
        pos += std::char_traits<char>::length(to);
        changed = true;
    }
    return changed;
}

static bool translate_utf8(const std::string &in, QString &out)
{
    if (in.empty()) return false;
    auto &m = exact_map();
    auto it = m.find(in);
    if (it != m.end()) {
        out = QString::fromUtf8(it->second);
        return true;
    }

    std::string s = in;
    bool mod = false;

    // Breadcrumbs & headers (ex: "Storage / Installed apps", "§ 03.03 MANAGEMENT / STORAGE", "368 PROCESSES · 18:18")
    mod |= replace_all(s, "Storage / Installed apps", "Stocare / Programe instalate");
    mod |= replace_all(s, "Storage / Drives", "Stocare / Unități");
    mod |= replace_all(s, "Storage / Folders", "Stocare / Foldere");
    mod |= replace_all(s, "MANAGEMENT / STORAGE", "ADMINISTRARE / STOCARE");
    mod |= replace_all(s, "MANAGEMENT / SERVICES", "ADMINISTRARE / SERVICII");
    mod |= replace_all(s, "MANAGEMENT / STARTUP", "ADMINISTRARE / PORNIRE");
    mod |= replace_all(s, "MANAGEMENT / POWER", "ADMINISTRARE / ENERGIE");
    mod |= replace_all(s, "SYSTEM / OVERVIEW", "SISTEM / PREZENTARE GENERALĂ");
    mod |= replace_all(s, "SYSTEM / PERFORMANCE", "SISTEM / PERFORMANȚĂ");
    mod |= replace_all(s, "SYSTEM / HISTORY", "SISTEM / ISTORIC");
    mod |= replace_all(s, "ACTIVITY / PROCESSES", "ACTIVITATE / PROCESE");
    mod |= replace_all(s, "ACTIVITY / CONNECTIONS", "ACTIVITATE / CONEXIUNI");
    mod |= replace_all(s, "ACTIVITY / OPEN FILES", "ACTIVITATE / FIȘIERE DESCHISE");
    mod |= replace_all(s, "01 SYSTEM", "01 SISTEM");
    mod |= replace_all(s, "02 ACTIVITY", "02 ACTIVITATE");
    mod |= replace_all(s, "03 MANAGEMENT", "03 ADMINISTRARE");
    mod |= replace_all(s, " PROCESSES", " PROCESE");
    mod |= replace_all(s, " processes", " procese");
    mod |= replace_all(s, "App files", "Fișiere programe");
    mod |= replace_all(s, "Installed apps", "Programe instalate");
    mod |= replace_all(s, "Find an installed app", "Găsește un program instalat");
    mod |= replace_all(s, "Your data ", "Datele tale ");
    mod |= replace_all(s, "· App ", "· Program ");
    if (s.rfind("App ", 0) == 0) {
        s.replace(0, 4, "Program ");
        mod = true;
    }
    if (s.rfind("Clear the cache of ", 0) == 0) {
        s.replace(0, 19, "Curăță cache-ul pentru ");
        mod = true;
    }
    if (s.rfind("Remove ", 0) == 0) {
        s.replace(0, 7, "Elimină ");
        mod = true;
    }
    if (s.rfind("Hourly peaks for ", 0) == 0) {
        s.replace(0, 17, "Vârfuri orare pentru ");
        mod = true;
    }
    mod |= replace_all(s, " drive connected", " unitate conectată");
    mod |= replace_all(s, " drives connected", " unități conectate");
    mod |= replace_all(s, " · Peak ", " · Vârf ");

    if (mod) {
        out = QString::fromUtf8(s.c_str());
        return true;
    }
    return false;
}

using SetTextFn = void (*)(void *, const QString &);
static SetTextFn g_real_qtext_settext = nullptr;
static SetTextFn g_real_btn_settext = nullptr;
static SetTextFn g_real_action_settext = nullptr;
static SetTextFn g_real_tooltip_settext = nullptr;
static SetTextFn g_real_tf_setplaceholder = nullptr;
static SetTextFn g_real_sf_setplaceholder = nullptr;
static SetTextFn g_real_ta_setplaceholder = nullptr;
static SetTextFn g_real_win_settitle = nullptr;
static std::once_flag g_syms_once;

static void init_syms()
{
    std::call_once(g_syms_once, []() {
        g_real_qtext_settext = reinterpret_cast<SetTextFn>(dlsym(RTLD_NEXT, "_ZN10QQuickText7setTextERK7QString"));
        g_real_btn_settext = reinterpret_cast<SetTextFn>(dlsym(RTLD_NEXT, "_ZN20QQuickAbstractButton7setTextERK7QString"));
        g_real_action_settext = reinterpret_cast<SetTextFn>(dlsym(RTLD_NEXT, "_ZN12QQuickAction7setTextERK7QString"));
        g_real_tooltip_settext = reinterpret_cast<SetTextFn>(dlsym(RTLD_NEXT, "_ZN13QQuickToolTip7setTextERK7QString"));
        g_real_tf_setplaceholder = reinterpret_cast<SetTextFn>(dlsym(RTLD_NEXT, "_ZN15QQuickTextField18setPlaceholderTextERK7QString"));
        g_real_sf_setplaceholder = reinterpret_cast<SetTextFn>(dlsym(RTLD_NEXT, "_ZN17QQuickSearchField18setPlaceholderTextERK7QString"));
        g_real_ta_setplaceholder = reinterpret_cast<SetTextFn>(dlsym(RTLD_NEXT, "_ZN14QQuickTextArea18setPlaceholderTextERK7QString"));
        g_real_win_settitle = reinterpret_cast<SetTextFn>(dlsym(RTLD_NEXT, "_ZN7QWindow8setTitleERK7QString"));
    });
}

#define HOOK_SETTER(SYM_NAME, REAL_PTR)                                         \
extern "C" void SYM_NAME(void *self, const QString &text)                       \
{                                                                               \
    init_syms();                                                                \
    if (!(REAL_PTR)) return;                                                    \
    if (g_in_hook || text.isEmpty() || text.size() > 260) {                     \
        (REAL_PTR)(self, text);                                                 \
        return;                                                                 \
    }                                                                           \
    g_in_hook = true;                                                           \
    QString tr;                                                                 \
    if (translate_utf8(text.toUtf8().toStdString(), tr))                        \
        (REAL_PTR)(self, tr);                                                   \
    else                                                                        \
        (REAL_PTR)(self, text);                                                 \
    g_in_hook = false;                                                          \
}

HOOK_SETTER(_ZN10QQuickText7setTextERK7QString, g_real_qtext_settext)
HOOK_SETTER(_ZN20QQuickAbstractButton7setTextERK7QString, g_real_btn_settext)
HOOK_SETTER(_ZN12QQuickAction7setTextERK7QString, g_real_action_settext)
HOOK_SETTER(_ZN13QQuickToolTip7setTextERK7QString, g_real_tooltip_settext)
HOOK_SETTER(_ZN15QQuickTextField18setPlaceholderTextERK7QString, g_real_tf_setplaceholder)
HOOK_SETTER(_ZN17QQuickSearchField18setPlaceholderTextERK7QString, g_real_sf_setplaceholder)
HOOK_SETTER(_ZN14QQuickTextArea18setPlaceholderTextERK7QString, g_real_ta_setplaceholder)
HOOK_SETTER(_ZN7QWindow8setTitleERK7QString, g_real_win_settitle)
