// Startfenster des Pakets: beim ersten Start die eigene Disc auswaehlen und das Spiel bauen lassen, danach nur noch starten.
// Bedienbar mit Maus, Tastatur und Gamepad. Aussehen wie das Setup-Menue des Spiels.
//
// start [DISC]             DISC: gleich diese Datei nehmen
// start --ordner           zeigt, wo Spiel und Spielstand liegen
// ZACKWIKI_ORDNER=ORDNER   anderer Platz fuer Spiel und Spielstand, dann ohne Frage beim ersten Start
//
// Den beim ersten Start gewaehlten Platz merkt sich platz.txt im ueblichen Ordner.

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include "setup_menu_fonts.inc"
#include "setup_menu_paint.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#ifndef _WIN32
#include <sys/statvfs.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
namespace paint = setup_menu::paint;

namespace {

constexpr ImU32 kDark = IM_COL32(16, 14, 8, 255), kGold = IM_COL32(252, 196, 52, 255), kLight = IM_COL32(250, 238, 212, 255), kLightFaded = IM_COL32(214, 190, 150, 255);
constexpr ImU32 kInk = IM_COL32(62, 34, 14, 255), kInkFaded = IM_COL32(122, 84, 46, 255), kRed = IM_COL32(120, 18, 8, 255);

#ifdef _WIN32
constexpr const char* kExe = ".exe";
#else
constexpr const char* kExe = "";
#endif

std::string Utf8(const fs::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}
fs::path Path(const std::string& text) { return fs::path(std::u8string(text.begin(), text.end())); }

constexpr const char* kFolderName = "ZackWikiRecomp";

fs::path UsualFolder() {
#ifdef _WIN32
    if (const char* local = SDL_getenv("LOCALAPPDATA")) return Path(local) / kFolderName;
#else
    if (const char* data = SDL_getenv("XDG_DATA_HOME"); data != nullptr && *data == '/') return Path(data) / kFolderName;
    if (const char* home = SDL_getenv("HOME")) return Path(home) / ".local/share" / kFolderName;
#endif
    return fs::current_path() / kFolderName;
}

bool Folder(const fs::path& path) {
    std::error_code error;
    return fs::is_directory(path, error);
}
// Hier war das Spiel schon einmal eingerichtet
bool Used(const fs::path& path) {
    std::error_code error;
    return fs::is_regular_file(path / "work" / "disc" / "sys" / "main.dol", error) || fs::is_regular_file(path / "portable.txt", error);
}

struct Place {
    fs::path data;
    bool ask = false;     // erster Start: der Spieler darf waehlen
    bool missing = false; // der gemerkte Ordner ist nicht da, zum Beispiel ohne SD-Karte
    bool forced = false;  // aus ZACKWIKI_ORDNER, wird nicht gemerkt
};

Place FindPlace() {
    if (const char* chosen = SDL_getenv("ZACKWIKI_ORDNER"); chosen != nullptr && *chosen != 0) return {fs::absolute(Path(chosen)), false, false, true};
    const fs::path usual = UsualFolder();
    std::ifstream in(usual / "platz.txt");
    std::string line;
    if (std::getline(in, line) && !line.empty()) {
        const fs::path data = Path(line);
        return {data, !Used(data), !Folder(data), false}; // abgebrochen, bevor die Disc gelesen war: noch einmal fragen, dieser Platz steht schon da
    }
    return {usual, !Used(usual), false, false};
}

void Remember(const Place& place) {
    if (place.forced) return;
    const fs::path usual = UsualFolder(), note = usual / "platz.txt";
    std::error_code error;
    if (place.data == usual) {
        fs::remove(note, error);
        return;
    }
    fs::create_directories(usual, error);
    std::ofstream(note, std::ios::binary) << Utf8(place.data) << '\n';
}

// Ordner, in dem das Spiel landet, wenn der Spieler base waehlt: ein eigener Unterordner, damit nichts verstreut wird
fs::path Inside(const fs::path& base) { return Used(base) || base.filename() == kFolderName ? base : base / kFolderName; }

// Freier Platz in GB, -1 wenn unbekannt. Der Ordner muss noch nicht da sein.
int FreeSpace(fs::path path) {
    while (!Folder(path) && path != path.parent_path()) path = path.parent_path();
    std::error_code error;
    const fs::space_info space = fs::space(path, error);
    return error ? -1 : static_cast<int>(space.available >> 30);
}

// ---- Sprache. Tabelle in texte.tsv, der deutsche Text ist der Schluessel

std::string g_language = "en";
std::map<std::string, std::string> g_texts;

void LoadTexts(const fs::path& package) {
    static constexpr std::array kLanguages{"de", "en", "fr", "it", "es"}; // Spalten der Tabelle, dieselben wie im Spiel
    std::string wanted;
    if (const char* forced = SDL_getenv("ZACKWIKI_SPRACHE")) wanted = forced;
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    for (int i = 0; i < count && wanted.empty(); ++i)
        if (std::find_if(kLanguages.begin(), kLanguages.end(), [&](const char* l) { return SDL_strcmp(l, locales[i]->language) == 0; }) != kLanguages.end()) wanted = locales[i]->language;
    SDL_free(locales);
    size_t column = 1;
    for (size_t i = 0; i < kLanguages.size(); ++i) if (wanted == kLanguages[i]) column = i;
    g_language = kLanguages[column];
    std::ifstream in(package / "werkzeug" / "texte.tsv");
    for (std::string line; std::getline(in, line);) {
        std::vector<std::string> cells;
        std::istringstream row(line);
        for (std::string cell; std::getline(row, cell, '\t');) {
            for (size_t at; (at = cell.find("\\n")) != std::string::npos;) cell.replace(at, 2, "\n");
            cells.push_back(cell);
        }
        if (cells.size() == kLanguages.size()) g_texts[cells[0]] = cells[column];
    }
}

std::string T(const std::string& text, const std::string& value = {}) {
    const auto it = g_texts.find(text);
    std::string out = it != g_texts.end() ? it->second : text;
    if (const size_t at = out.find("{0}"); at != std::string::npos) out.replace(at, 3, value);
    return out;
}

// ---- Dateien auswaehlen

struct Item {
    std::string name;
    fs::path path;
    bool folder;
};

bool LooksLikeDisc(const fs::path& path) {
    std::string end = Utf8(path.extension());
    std::transform(end.begin(), end.end(), end.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    static constexpr std::array kKnown{".iso", ".wbfs", ".rvz", ".wia", ".gcz", ".ciso", ".nfs", ".gcm", ".nkit"};
    return std::find(kKnown.begin(), kKnown.end(), end) != kKnown.end();
}

// Entpackte Disc: der Ordner selbst oder, wie Dolphin es anlegt, sein Unterordner DATA
bool UnpackedDisc(const fs::path& path) {
    for (const fs::path& base : {path, path / "DATA"}) {
        std::error_code error;
        if (fs::is_regular_file(base / "sys" / "main.dol", error) && fs::is_directory(base / "files", error)) return true;
    }
    return false;
}

std::vector<Item> Places() {
    std::vector<Item> places;
    const auto add = [&](std::string name, const fs::path& path) {
        std::error_code error;
        if (!path.empty() && fs::is_directory(path, error)) places.push_back({std::move(name), path, true});
    };
    const auto known = [](SDL_Folder folder) {
        const char* path = SDL_GetUserFolder(folder);
        // SDL haengt einen Trenner an, der die Suche nach dem uebergeordneten Ordner stoert
        return path != nullptr ? (Path(path) / ".").lexically_normal().parent_path() : fs::path();
    };
    const fs::path home = known(SDL_FOLDER_HOME), downloads = known(SDL_FOLDER_DOWNLOADS);
    add(T("Downloads"), downloads.empty() ? home / "Downloads" : downloads);
    add(T("Schreibtisch"), known(SDL_FOLDER_DESKTOP));
    add(T("Persönlicher Ordner"), home);
#ifdef _WIN32
    for (char letter = 'C'; letter <= 'Z'; ++letter) add(T("Laufwerk {0}", std::string(1, letter)), std::string(1, letter) + ":\\");
#else
    // SD-Karten und USB-Laufwerke, auf dem Steam Deck unter /run/media
    const char* user = SDL_getenv("USER");
    for (const char* root : {"/run/media", "/media"}) {
        std::error_code error;
        for (fs::directory_iterator it(root, fs::directory_options::skip_permission_denied, error), end; !error && it != end; it.increment(error)) {
            std::error_code inner;
            bool deeper = false;
            for (fs::directory_iterator sub(it->path(), inner), last; user != nullptr && it->path().filename() == user && !inner && sub != last; sub.increment(inner)) {
                add(T("Laufwerk {0}", Utf8(sub->path().filename())), sub->path());
                deeper = true;
            }
            if (!deeper) add(T("Laufwerk {0}", Utf8(it->path().filename())), it->path());
        }
    }
    add(T("Ganzer Rechner"), "/");
#endif
    return places;
}

struct Browser {
    fs::path folder; // leer: die Orte
    std::vector<Item> items;
    int marked = 0;
    float scroll = 0;
    std::string note;
    bool folders = false; // einen Ordner waehlen statt einer Disc

    void Open(const fs::path& to, const fs::path& mark = {}) {
        std::vector<Item> found;
        note.clear();
        if (to.empty()) {
            found = Places();
        } else {
            std::error_code error;
            if (!folders && UnpackedDisc(to)) found.push_back({Utf8(to.filename()), to, false}); // man steht schon in der entpackten Disc
            for (fs::directory_iterator it(to, fs::directory_options::skip_permission_denied, error), end; !error && it != end; it.increment(error)) {
                std::error_code inner;
                const std::string name = Utf8(it->path().filename());
                if (name.empty() || name[0] == '.' || name[0] == '$') continue;
                if (it->is_directory(inner)) found.push_back({name, it->path(), folders || !UnpackedDisc(it->path())});
                else if (!folders && LooksLikeDisc(it->path())) found.push_back({name, it->path(), false});
            }
            if (error) {
                note = T("Dieser Ordner lässt sich nicht öffnen.");
                return;
            }
            std::sort(found.begin(), found.end(), [](const Item& a, const Item& b) {
                return a.folder != b.folder ? !a.folder : SDL_strcasecmp(a.name.c_str(), b.name.c_str()) < 0; // Discs zuerst
            });
        }
        if (folders && !to.empty()) found.insert(found.begin(), {T("Diesen Ordner nehmen"), to, false});
        folder = to;
        items = std::move(found);
        scroll = 0;
        const auto it = std::find_if(items.begin(), items.end(), [&](const Item& item) { return item.path == mark; });
        marked = it != items.end() ? static_cast<int>(it - items.begin()) : 0;
    }

    void Up() {
        if (folder.empty()) return;
        for (const Item& place : Places())
            if (place.path == folder) return Open({}, folder);
        const fs::path parent = folder.parent_path();
        Open(parent == folder ? fs::path() : parent, folder);
    }
};

// ---- Einrichtung im Hintergrund

struct Job {
    SDL_Process* process = nullptr;
    SDL_IOStream* output = nullptr;
    std::string line, text, error;
    int percent = 0;
    bool differs = false; // nur Abweichungen vom Vorbild, der Spieler darf sie hinnehmen

    bool Start(const std::vector<std::string>& arguments) {
        std::vector<const char*> raw;
        for (const std::string& a : arguments) raw.push_back(a.c_str());
        raw.push_back(nullptr);
        *this = {};
        const SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, raw.data());
        SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_APP);
        SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
        process = SDL_CreateProcessWithProperties(props);
        SDL_DestroyProperties(props);
        if (process == nullptr) error = T("Die Einrichtung lässt sich nicht starten: {0}", SDL_GetError());
        else output = SDL_GetProcessOutput(process);
        return process != nullptr;
    }

    void Read() {
        char buffer[512];
        size_t count;
        while (output != nullptr && (count = SDL_ReadIO(output, buffer, sizeof(buffer))) > 0)
            for (size_t i = 0; i < count; ++i) {
                if (buffer[i] != '\n') {
                    if (buffer[i] != '\r') line += buffer[i];
                    continue;
                }
                if (const size_t bar = line.find('|'); bar != std::string::npos) {
                    if (line.compare(0, bar, "ABWEICHUNG") == 0) differs = true, error = line.substr(bar + 1);
                    else if (line.compare(0, bar, "FEHLER") == 0) error = line.substr(bar + 1);
                    else percent = std::atoi(line.c_str()), text = line.substr(bar + 1);
                }
                line.clear();
            }
    }

    // Laeuft noch: false. Sonst fertig, code ist der Rueckgabewert.
    bool Finished(int& code) {
        Read();
        if (!SDL_WaitProcess(process, false, &code)) return false;
        Read();
        SDL_DestroyProcess(process);
        process = nullptr;
        if (code != 0 && error.empty()) error = T("Die Einrichtung wurde unerwartet beendet (Code {0}).", std::to_string(code));
        return true;
    }

    void Stop() {
        if (process == nullptr) return;
        // Mit --begleitet hoert die Einrichtung samt Compilern auf, sobald ihre Eingabe endet. Das gilt auch, wenn dieses Fenster abstuerzt.
        SDL_CloseIO(SDL_GetProcessInput(process));
        for (int i = 0; i < 500 && !SDL_WaitProcess(process, false, nullptr); ++i) SDL_Delay(10);
        if (!SDL_WaitProcess(process, false, nullptr)) {
            SDL_KillProcess(process, true);
            SDL_WaitProcess(process, true, nullptr);
        }
        SDL_DestroyProcess(process);
        process = nullptr;
    }
};

// ---- Spiel starten

std::string TomlText(const fs::path& path) {
    std::string text;
    for (const char c : Utf8(path)) {
        if (c == '\\' || c == '"') text += '\\';
        text += c;
    }
    return "\"" + text + "\"";
}

// Das Spiel legt alles neben portable.txt ab. Die beiden Pfade werden bei jedem Start gesetzt, der Ordner darf also umziehen.
void WriteConfig(const fs::path& data) {
    const fs::path file = data / "UserData" / "Config.toml";
    fs::create_directories(data / "UserData" / "nand");
    fs::create_directories(data / "mods");
    std::ofstream(data / "portable.txt") << T("Spielstand, Einstellungen und Mods von Zack & Wiki liegen in diesem Ordner.") << '\n';
    std::vector<std::string> lines;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    in.close();
#ifdef _WIN32
    const char* const api = "graphics_api = \"vulkan\""; // damit laufen alle Tests. Geht es nicht, stellt das Spiel selbst auf "auto"
#else
    const char* const api = "graphics_api = \"auto\"";
#endif
    if (lines.empty()) lines = {"[video]", api, "widescreen = true", "force_aspect = true", "vsync = true", "show_fps = false", "", "[network]", "enabled = false", "", "[paths]"};
    const std::vector<std::string> before = lines;
    const auto set = [&](const std::string& key, const std::string& value) {
        const auto it = std::find_if(lines.begin(), lines.end(), [&](const std::string& line) { return line.rfind(key + " =", 0) == 0; });
        if (it != lines.end()) {
            *it = key + " = " + value;
            return;
        }
        auto section = std::find(lines.begin(), lines.end(), "[paths]");
        if (section == lines.end()) section = lines.insert(lines.end(), "[paths]");
        lines.insert(section + 1, key + " = " + value);
    };
    set("dvd_root", TomlText(data / "work" / "disc"));
    set("nand_root", TomlText(data / "UserData" / "nand"));
    if (lines == before && fs::exists(file)) return;
    const fs::path fresh = data / "UserData" / "Config.neu";
    {
        std::ofstream out(fresh);
        for (const std::string& line : lines) out << line << '\n';
    }
    fs::rename(fresh, file);
}

int RunGame(const fs::path& data) {
    WriteConfig(data);
    const std::string game = Utf8(data / "spiel" / (std::string("WiiCompiled") + kExe));
#ifdef _WIN32
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "WIICOMPILED_MODS", Utf8(data / "mods").c_str(), false);
    const char* arguments[] = {game.c_str(), nullptr};
    SDL_Process* process = SDL_CreateProcess(arguments, false);
    if (process == nullptr) return SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Zack & Wiki", SDL_GetError(), nullptr), 1;
    int code = 0;
    SDL_WaitProcess(process, true, &code);
    SDL_DestroyProcess(process);
    return code;
#else
    setenv("WIICOMPILED_MODS", Utf8(data / "mods").c_str(), 0);
    execl(game.c_str(), game.c_str(), nullptr); // Steam sieht so nur ein Programm
    std::perror("Zack & Wiki");
    return 1;
#endif
}

// ---- Fenster

// Fuer Tests: ZACKWIKI_TESTPAD="11 0" steckt ein Gamepad an und drueckt jede Sekunde eine Taste (Nummern aus SDL_GamepadButton)
class TestPad {
public:
    void Open() {
        const char* script = SDL_getenv("ZACKWIKI_TESTPAD");
        if (script == nullptr) return;
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Test gamepad";
        desc.vendor_id = 0x1209;
        desc.product_id = 0x0001;
        m_joystick = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
        m_script.str(script);
        m_next = SDL_GetTicks() + 1000;
    }
    void Frame() {
        if (m_joystick == nullptr || SDL_GetTicks() < m_next) return;
        m_next = SDL_GetTicks() + (m_down ? 900 : 100);
        if (!m_down && !(m_script >> m_button)) return;
        m_down = !m_down;
        SDL_SetJoystickVirtualButton(m_joystick, m_button, m_down);
    }

private:
    SDL_Joystick* m_joystick = nullptr;
    std::istringstream m_script;
    Uint64 m_next = 0;
    int m_button = 0;
    bool m_down = false;
};

constexpr int kNeeded = 6; // GB, wie in Programm.cs

class Window {
public:
    Window(fs::path package, Place place) : m_package(std::move(package)), m_place(std::move(place)) {}

    // true: weiter geht es. Installed(): das Spiel ist gebaut, sonst muss der Ordner in Chosen() erst geprueft werden.
    bool Run(bool discNeeded, const std::string& disc);
    bool Installed() const { return m_installed; }
    const Place& Chosen() const { return m_place; }

private:
    enum class Page { Missing, Place, Folder, Choose, Work, Error };

    std::vector<std::string> Command(std::initializer_list<std::string> more) const {
        std::vector<std::string> command{Utf8(m_package / "werkzeug" / (std::string("einrichtung") + kExe)), "--paket", Utf8(m_package), "--ziel", Utf8(m_place.data), "--sprache", g_language, "--begleitet"};
        command.insert(command.end(), more);
        return command;
    }
    void Install(const std::string& disc, bool anyway = false) {
        m_disc = disc;
        Remember(m_place); // schon jetzt, damit es nach einem Abbruch dort weitergeht
        std::vector<std::string> command = disc.empty() ? Command({}) : Command({"--disc", disc});
        if (anyway) command.emplace_back("--trotzdem");
        m_page = m_job.Start(command) ? Page::Work : Page::Error;
    }
    ImFont* Font(const std::array<ImFont*, 4>& fonts, float size) const {
        const auto it = std::find_if(fonts.begin(), fonts.end(), [&](const ImFont* font) { return font->FontSize >= size * 0.97f; });
        return it != fonts.end() ? *it : fonts.back();
    }
    float Write(ImVec2 at, float size, ImU32 color, const std::string& text, float wrap = 0, bool title = false) {
        ImFont* font = Font(title ? m_title : m_text, size);
        m_list->AddText(font, size, at, color, text.c_str(), nullptr, wrap);
        return font->CalcTextSizeA(size, FLT_MAX, wrap, text.c_str()).y;
    }
    std::string Shorten(std::string text, float size, float width) const {
        ImFont* font = Font(m_text, size);
        const auto wide = [&](const std::string& t) { return font->CalcTextSizeA(size, FLT_MAX, 0, t.c_str()).x > width; };
        if (!wide(text)) return text;
        while (text.size() > 4 && wide("…" + text)) { // das Ende eines Pfads sagt mehr
            size_t cut = 1;
            while (cut < text.size() && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) ++cut;
            text.erase(0, cut);
        }
        return "…" + text;
    }
    bool Hint(float& right, float y, const char* key, const char* what);
    void Frame(float w, float h);
    void Missing(ImVec2 min, ImVec2 max);
    void Where(ImVec2 min, ImVec2 max);
    void TakePlace();
    void Choose(Browser& browser, const std::string& question, ImVec2 min, ImVec2 max);
    void Work(ImVec2 min, ImVec2 max);
    void Failed(ImVec2 min, ImVec2 max);

    fs::path m_package;
    ::Place m_place;
    std::string m_note; // warum der Platz nicht geht
    int m_row = 0, m_free = -1;
    std::string m_disc;
    Page m_page = Page::Choose;
    Browser m_browser, m_folders;
    Job m_job;
    ImDrawList* m_list = nullptr;
    std::array<ImFont*, 4> m_text{}, m_title{};
    float m_unit = 8;
    bool m_gamepad = false, m_mouse = false, m_accept = false, m_back = false, m_anyway = false, m_quit = false, m_done = false, m_installed = false;
};

bool Window::Hint(float& right, float y, const char* key, const char* what) {
    const float size = m_unit * 2.9f, high = m_unit * 4.3f, pad = m_unit;
    ImFont* font = Font(m_text, size);
    const float whatWidth = font->CalcTextSizeA(size, FLT_MAX, 0, what).x, keyText = font->CalcTextSizeA(size, FLT_MAX, 0, key).x;
    const float keyWidth = std::max(high, keyText + pad * 2), left = right - whatWidth - keyWidth - pad;
    const ImVec2 min{left, y}, max{left + keyWidth, y + high};
    const bool hovered = m_mouse && ImGui::IsMouseHoveringRect(min, {right, max.y}, false);
    const float round = m_gamepad ? high * 0.5f : m_unit * 0.5f;
    m_list->AddRectFilled(min, max, IM_COL32(86, 48, 22, 235), round);
    m_list->AddRect(min, max, hovered ? kLight : IM_COL32(190, 140, 66, 255), round, 0, std::max(1.0f, m_unit * 0.14f));
    Write({left + (keyWidth - keyText) * 0.5f, y + (high - size) * 0.5f}, size, kLight, key);
    Write({max.x + pad, y + (high - size) * 0.5f}, size, hovered ? kLight : kLightFaded, what);
    right = left - m_unit * 3;
    return hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
}

// Der gemerkte Ordner ist nicht da. Taucht er wieder auf, geht es von selbst weiter.
void Window::Missing(ImVec2 min, ImVec2 max) {
    const float in = m_unit * 5, size = m_unit * 3.4f, width = max.x - min.x - in * 2;
    float y = min.y + in;
    y += Write({min.x + in, y}, m_unit * 5, kRed, T("Der Ordner mit dem Spiel fehlt"), 0, true) + m_unit * 2.5f;
    y += Write({min.x + in, y}, size, kInkFaded, Shorten(Utf8(m_place.data), size, width)) + m_unit * 2.5f;
    Write({min.x + in, y}, size, kInk, T("Steckt die SD-Karte oder das Laufwerk? Sobald der Ordner wieder da ist, geht es von selbst weiter."), width);
    if (ImGui::GetFrameCount() % 30 == 0 && Folder(m_place.data)) m_place.missing = false, m_done = true;
    else if (m_accept) m_place = {UsualFolder(), true, false, false}, m_free = FreeSpace(m_place.data), m_page = Page::Place;
    else if (m_back) m_quit = true;
}

void Window::TakePlace() {
    if (Used(m_place.data)) { // schon eingerichtet, zum Beispiel ein verschobener Ordner: nur noch pruefen
        m_place.ask = false;
        m_done = true;
        return;
    }
    if (m_free >= 0 && m_free < kNeeded) return; // steht schon in Rot da
    std::error_code error;
    const bool fresh = !Folder(m_place.data);
    fs::create_directories(m_place.data, error);
    const fs::path trial = m_place.data / "schreibtest.tmp";
    const bool written = !error && static_cast<bool>(std::ofstream(trial) << "x" << std::flush);
    fs::remove(trial, error);
    m_note = written ? "" : T("In diesen Ordner lässt sich nicht schreiben.");
#ifndef _WIN32
    struct statvfs drive {};
    if (written && statvfs(m_place.data.c_str(), &drive) == 0 && (drive.f_flag & ST_NOEXEC) != 0)
        m_note = T("Auf diesem Laufwerk dürfen keine Programme starten. Bitte einen anderen Ordner wählen.");
#endif
    if (fresh) fs::remove(m_place.data, error); // die Einrichtung legt ihn wieder an, beim Umentscheiden bleibt nichts liegen
    if (!m_note.empty()) return;
    if (m_disc.empty()) m_page = Page::Choose;
    else Install(m_disc);
}

void Window::Where(ImVec2 min, ImVec2 max) {
    const float in = m_unit * 5, size = m_unit * 3.4f, width = max.x - min.x - in * 2;
    float y = min.y + in;
    y += Write({min.x + in, y}, m_unit * 5, kInk, T("Wohin soll das Spiel?"), 0, true) + m_unit * 2.5f;
    y += Write({min.x + in, y}, size, kInk, T("In diesem Ordner liegen dann das Spiel, dein Spielstand und deine Mods. Beim Einrichten sind 6 GB nötig, danach belegt es etwa 2 GB."), width) + m_unit * 3;

    const auto pressed = [](std::initializer_list<ImGuiKey> keys) { return std::any_of(keys.begin(), keys.end(), [](ImGuiKey key) { return ImGui::IsKeyPressed(key, true); }); };
    if (pressed({ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown})) m_row = 1;
    if (pressed({ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp})) m_row = 0;
    const bool used = Used(m_place.data), tight = !used && m_free >= 0 && m_free < kNeeded;
    bool open = m_accept;
    const auto row = [&](int index, float high) {
        const ImVec2 a{min.x + in * 0.6f, y}, b{max.x - in * 0.6f, y + high};
        if (m_mouse && ImGui::IsMouseHoveringRect(a, b, false)) {
            m_row = index;
            open |= ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        }
        if (m_row == index) m_list->AddRectFilled(a, b, IM_COL32(178, 112, 40, 90), m_unit * 0.5f);
        return m_row == index ? kRed : kInk;
    };
    const float line = m_unit * 4.4f, pad = m_unit * 1.2f, first = line * 3 + pad * 2;
    const ImU32 here = row(0, first);
    Write({min.x + in, y + pad}, size, here, used ? T("Diesen Ordner nehmen") : T("Hier einrichten"));
    Write({min.x + in, y + pad + line}, size, kInkFaded, Shorten(Utf8(m_place.data), size, width));
    std::string state;
    if (used) state = T("Hier liegt schon ein Zack & Wiki, es wird weiter benutzt.");
    else if (tight) state = T("Nur {0} GB frei, nötig sind 6 GB", std::to_string(m_free));
    else if (m_free >= 0) state = T("{0} GB frei", std::to_string(m_free));
    Write({min.x + in, y + pad + line * 2}, size, tight ? kRed : kInkFaded, state);
    y += first + m_unit;
    const float second = line + pad * 2;
    const ImU32 other = row(1, second);
    Write({min.x + in, y + pad}, size, other, T("Anderen Ordner wählen"));
    y += second + m_unit * 1.5f;
    if (!m_note.empty()) Write({min.x + in, y}, size, kRed, m_note, width);
    else if (!m_disc.empty()) Write({min.x + in, y}, size, kInkFaded, T("Disc: {0}", Utf8(Path(m_disc).filename())));

    if (open && m_row == 0) TakePlace();
    else if (open) m_folders.Open({}), m_page = Page::Folder;
    else if (m_back) m_quit = true;
}

void Window::Choose(Browser& browser, const std::string& question, ImVec2 min, ImVec2 max) {
    const float in = m_unit * 3, size = m_unit * 3.4f, row = m_unit * 5.4f;
    float y = min.y + in;
    if (browser.folder.empty())
        y += Write({min.x + in, y}, size, kInk, question, max.x - min.x - in * 2);
    else
        y += Write({min.x + in, y}, size, kInk, Shorten(Utf8(browser.folder), size, max.x - min.x - in * 2));
    y += m_unit * 1.2f;
    m_list->AddLine({min.x + in, y}, {max.x - in, y}, kInkFaded, m_unit * 0.15f);
    y += m_unit * 0.8f;

    auto& items = browser.items;
    const int count = static_cast<int>(items.size()), visible = std::max(1, static_cast<int>((max.y - in * 0.6f - y) / row));
    if (count == 0) Write({min.x + in, y + m_unit}, size, kInkFaded, T("Hier liegt keine Disc."));
    const auto pressed = [](std::initializer_list<ImGuiKey> keys) { return std::any_of(keys.begin(), keys.end(), [](ImGuiKey key) { return ImGui::IsKeyPressed(key, true); }); };
    int& marked = browser.marked;
    const int before = marked;
    if (pressed({ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown})) ++marked;
    if (pressed({ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp})) --marked;
    if (pressed({ImGuiKey_PageDown, ImGuiKey_GamepadR1})) marked += visible;
    if (pressed({ImGuiKey_PageUp, ImGuiKey_GamepadL1})) marked -= visible;
    marked = std::clamp(marked, 0, std::max(0, count - 1));
    float& top = browser.scroll;
    if (m_mouse && ImGui::GetIO().MouseWheel != 0) top -= ImGui::GetIO().MouseWheel * 3;
    if (marked != before) top = std::clamp(top, static_cast<float>(marked - visible + 1), static_cast<float>(marked));
    top = std::clamp(std::floor(top), 0.0f, static_cast<float>(std::max(0, count - visible)));
    if (browser.marked >= visible && before == marked && !m_mouse) top = std::max(top, static_cast<float>(marked - visible + 1));

    bool open = m_accept && count > 0;
    for (int i = static_cast<int>(top); i < count && i < static_cast<int>(top) + visible; ++i) {
        const float at = y + (static_cast<float>(i) - top) * row;
        const ImVec2 a{min.x + in * 0.6f, at}, b{max.x - in * 0.6f, at + row};
        if (m_mouse && ImGui::IsMouseHoveringRect(a, b, false)) {
            marked = i;
            open |= ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        }
        const bool here = i == marked;
        if (here) m_list->AddRectFilled(a, b, IM_COL32(178, 112, 40, 90), m_unit * 0.5f);
        const Item& item = items[static_cast<size_t>(i)];
        const ImU32 color = here ? kRed : item.folder ? kInkFaded : kInk;
        const float ix = min.x + in, mid = at + row * 0.5f, u = m_unit;
        if (item.folder || browser.folders) {
            m_list->AddRectFilled({ix, mid - u * 1.15f}, {ix + u * 1.3f, mid}, color, u * 0.2f);
            m_list->AddRectFilled({ix, mid - u * 0.8f}, {ix + u * 2.8f, mid + u * 1.1f}, color, u * 0.25f);
        } else {
            m_list->AddCircleFilled({ix + u * 1.4f, mid}, u * 1.35f, color);
            m_list->AddCircleFilled({ix + u * 1.4f, mid}, u * 0.4f, IM_COL32(232, 208, 158, 255));
        }
        m_list->PushClipRect({ix, a.y}, {max.x - in, b.y}, true);
        Write({ix + u * 4, mid - size * 0.5f}, size, color, item.name);
        m_list->PopClipRect();
    }
    if (count > visible) {
        const float x = max.x - in * 0.45f, track = row * static_cast<float>(visible), part = static_cast<float>(visible) / static_cast<float>(count);
        m_list->AddRectFilled({x, y}, {x + m_unit * 0.4f, y + track}, IM_COL32(150, 108, 60, 90), m_unit * 0.2f);
        const float from = y + track * top / static_cast<float>(count);
        m_list->AddRectFilled({x, from}, {x + m_unit * 0.4f, from + track * part}, kInkFaded, m_unit * 0.2f);
    }
    if (!browser.note.empty()) Write({min.x + in, max.y - in - size}, size, kRed, browser.note);

    if (open) {
        const Item chosen = items[static_cast<size_t>(marked)];
        if (chosen.folder) browser.Open(chosen.path);
        else if (browser.folders) m_place.data = Inside(chosen.path), m_free = FreeSpace(m_place.data), m_note.clear(), m_row = 0, m_page = Page::Place;
        else Install(Utf8(chosen.path));
    } else if (m_back) {
        if (!browser.folder.empty()) browser.Up();
        else if (m_place.ask) {
            if (!browser.folders) m_disc.clear(); // von der Discwahl zurueck: dort waehlt der Spieler neu
            m_page = Page::Place;
        }
        else m_quit = true;
    }
}

void Window::Work(ImVec2 min, ImVec2 max) {
    int code = 0;
    if (m_job.Finished(code)) {
        if (code == 0) m_done = m_installed = true;
        else m_page = Page::Error;
        return;
    }
    const float in = m_unit * 5, size = m_unit * 3.4f, width = max.x - min.x - in * 2;
    float y = min.y + in;
    y += Write({min.x + in, y}, m_unit * 5, kInk, m_disc.empty() ? T("Das Spiel wird neu gebaut") : T("Das Spiel wird eingerichtet"), 0, true) + m_unit * 2.5f;
    y += Write({min.x + in, y}, size, kInk, T("Aus deiner Disc entsteht jetzt das Spiel für diesen Rechner. Das ist nur beim ersten Start und nach einem Update nötig und dauert "
               "je nach Rechner eine bis zehn Minuten."), width) + m_unit * 5;
    const float high = m_unit * 1.8f, part = static_cast<float>(m_job.percent) / 100.0f;
    m_list->AddRectFilled({min.x + in, y}, {min.x + in + width, y + high}, IM_COL32(150, 108, 60, 110), high * 0.5f);
    m_list->AddRectFilled({min.x + in, y}, {min.x + in + std::max(high, width * part), y + high}, IM_COL32(176, 34, 16, 255), high * 0.5f);
    y += high + m_unit * 1.5f;
    Write({min.x + in, y}, size, kInk, m_job.text.empty() ? T("Vorbereitung") : m_job.text);
    const std::string percent = std::to_string(m_job.percent) + " %";
    Write({min.x + in + width - Font(m_text, size)->CalcTextSizeA(size, FLT_MAX, 0, percent.c_str()).x, y}, size, kInk, percent);
    if (m_back) m_quit = true;
}

void Window::Failed(ImVec2 min, ImVec2 max) {
    const float in = m_unit * 5, size = m_unit * 3.4f;
    float y = min.y + in;
    y += Write({min.x + in, y}, m_unit * 5, kRed, T("Das hat nicht geklappt"), 0, true) + m_unit * 2.5f;
    m_list->PushClipRect(min, {max.x, max.y - in * 0.5f}, true);
    Write({min.x + in, y}, size, kInk, m_job.error, max.x - min.x - in * 2);
    m_list->PopClipRect();
    if (m_accept) {
        if (m_disc.empty()) Install({}); // die Disc ist schon da, nur das Bauen schlug fehl
        else m_page = Page::Choose, m_browser.Open(m_browser.folder, Path(m_disc));
    } else if (m_back) m_quit = true;
}

void Window::Frame(float w, float h) {
    m_unit = std::max(4.0f, std::min(h, w * 9.0f / 16.0f) / 100.0f);
    m_list = ImGui::GetBackgroundDrawList();
    m_list->AddRectFilledMultiColor({0, 0}, {w, h}, IM_COL32(58, 14, 8, 255), IM_COL32(58, 14, 8, 255), kDark, kDark);
    const float wide = std::min(w - m_unit * 8, m_unit * 150), left = (w - wide) * 0.5f, right = left + wide, name = m_unit * 7;
    paint::Text(m_list, Font(m_title, name), name, {left + m_unit * 0.25f, m_unit * 3.3f}, IM_COL32(0, 0, 0, 170), "ZACK & WIKI", m_unit * 0.2f);
    paint::Text(m_list, Font(m_title, name), name, {left, m_unit * 3}, kGold, "ZACK & WIKI", m_unit * 0.2f);
    const ImVec2 min{left, m_unit * 14}, max{right, h - m_unit * 9};
    paint::Parchment(m_list, min, max, m_unit, 40);

    float end = right;
    const Page page = m_page;
    const float y = h - m_unit * 6;
    const char *yes = m_gamepad ? "A" : "Enter", *no = m_gamepad ? "B" : "Esc";
    if (page == Page::Missing) {
        m_back |= Hint(end, y, no, T("Beenden").c_str());
        m_accept |= Hint(end, y, yes, T("Anderen Ordner wählen").c_str());
        Missing(min, max);
    } else if (page == Page::Place) {
        m_back |= Hint(end, y, no, T("Beenden").c_str());
        m_accept |= Hint(end, y, yes, T("Auswählen").c_str());
        Where(min, max);
    } else if (page == Page::Folder) {
        m_back |= Hint(end, y, no, T("Zurück").c_str());
        const bool take = !m_folders.folder.empty() && m_folders.marked == 0; // die erste Zeile nimmt diesen Ordner
        m_accept |= Hint(end, y, yes, T(take ? "Auswählen" : "Öffnen").c_str());
        Choose(m_folders, T("In welchen Ordner soll das Spiel? Es bekommt darin einen eigenen Unterordner."), min, max);
    } else if (page == Page::Choose) {
        m_back |= Hint(end, y, no, T(m_browser.folder.empty() && !m_place.ask ? "Beenden" : "Zurück").c_str());
        m_accept |= Hint(end, y, yes, T("Öffnen").c_str());
        Choose(m_browser, T("Wo liegt deine Disc von Zack & Wiki (Europa)? Erlaubt sind RVZ, WIA, NKit und entpackte Ordner, mit eigener Schlüsseldatei auch ISO, WBFS, CISO, GCZ und NFS."), min, max);
    } else if (page == Page::Work) {
        m_back |= Hint(end, y, no, T("Abbrechen").c_str());
        Work(min, max);
    } else {
        m_back |= Hint(end, y, no, T("Beenden").c_str());
        m_accept |= Hint(end, y, yes, T(m_disc.empty() ? "Noch einmal" : "Andere Datei").c_str());
        // Die Pruefsummen stammen von einer einzigen Disc, deshalb darf der Spieler sich darueber hinwegsetzen
        if (m_job.differs && (Hint(end, y, m_gamepad ? "X" : "T", T("Trotzdem nehmen").c_str()) || m_anyway)) return Install(m_disc, true);
        Failed(min, max);
    }
}

bool Window::Run(bool discNeeded, const std::string& disc) {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "Kein Fenster möglich: %s\n", SDL_GetError());
        return false;
    }
    const float scale = std::max(1.0f, SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay()));
    SDL_Window* window = SDL_CreateWindow("Zack & Wiki", static_cast<int>(1120 * scale), static_cast<int>(630 * scale), SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer* renderer = window != nullptr ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (renderer == nullptr) {
        std::fprintf(stderr, "Kein Fenster möglich: %s\n", SDL_GetError());
        SDL_Quit();
        return false;
    }
    SDL_SetRenderVSync(renderer, 1);
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad; // sonst liest ImGui das Gamepad nicht
    static constexpr ImWchar kRanges[] = {0x20, 0xFF, 0x2013, 0x2014, 0x2026, 0x2026, 0};
    for (size_t i = 0; i < 4; ++i) {
        constexpr std::array<float, 4> kSizes{17.0f, 24.0f, 36.0f, 64.0f};
        m_text[i] = io.Fonts->AddFontFromMemoryCompressedTTF(NotoSerifSemiBold_compressed_data, NotoSerifSemiBold_compressed_size, kSizes[i], nullptr, kRanges);
        m_title[i] = io.Fonts->AddFontFromMemoryCompressedTTF(NotoSerifCondensedBlack_compressed_data, NotoSerifCondensedBlack_compressed_size, kSizes[i], nullptr, kRanges);
    }
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
    ImGui_ImplSDLRenderer3_Init(renderer);

    TestPad pad;
    pad.Open();
    m_browser.Open({});
    m_folders.folders = true;
    m_free = FreeSpace(m_place.data);
    if (m_place.missing) m_page = Page::Missing, m_disc = disc;
    else if (!discNeeded) Install({});
    else if (m_place.ask) m_page = Page::Place, m_disc = disc;
    else if (!disc.empty()) Install(disc);
    // Fuer Bilder ohne Bedienung: nach so vielen Bildern eine BMP-Datei schreiben und aufhoeren
    const char* picture = SDL_getenv("ZACKWIKI_STARTBILD");
    int frames = 0;

    while (!m_quit && !m_done) {
        m_accept = m_back = m_anyway = false;
        pad.Frame();
        for (SDL_Event event; SDL_PollEvent(&event);) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            switch (event.type) {
            case SDL_EVENT_QUIT: m_quit = true; break;
            case SDL_EVENT_MOUSE_MOTION: m_mouse = m_mouse || std::abs(event.motion.xrel) + std::abs(event.motion.yrel) > 1; break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_WHEEL: m_mouse = true; m_gamepad = false; break;
            case SDL_EVENT_KEY_DOWN:
                m_mouse = m_gamepad = false;
                if (!event.key.repeat) {
                    m_accept |= event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER || event.key.key == SDLK_SPACE;
                    m_anyway |= event.key.key == SDLK_T;
                    m_back |= event.key.key == SDLK_ESCAPE || event.key.key == SDLK_BACKSPACE;
                }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                m_mouse = false; m_gamepad = true;
                m_accept |= event.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH;
                m_back |= event.gbutton.button == SDL_GAMEPAD_BUTTON_EAST;
                m_anyway |= event.gbutton.button == SDL_GAMEPAD_BUTTON_WEST;
                break;
            case SDL_EVENT_GAMEPAD_AXIS_MOTION:
                if (std::abs(static_cast<int>(event.gaxis.value)) > 16000) m_mouse = false, m_gamepad = true;
                break;
            case SDL_EVENT_DROP_FILE:
                if (event.drop.data == nullptr || !discNeeded || m_page == Page::Work) break;
                if (m_page == Page::Choose || m_page == Page::Error) Install(event.drop.data);
                else m_disc = event.drop.data; // erst der Platz, dann geht es damit los
                break;
            default: break;
            }
        }
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        Frame(io.DisplaySize.x, io.DisplaySize.y);
        ImGui::Render();
        SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        if (picture != nullptr && ++frames == 30) {
            SDL_Surface* surface = SDL_RenderReadPixels(renderer, nullptr);
            SDL_SaveBMP(surface, picture);
            SDL_DestroySurface(surface);
            m_quit = true;
        }
        SDL_RenderPresent(renderer);
        if ((SDL_GetWindowFlags(window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED)) != 0) SDL_Delay(50);
        else SDL_Delay(2);
    }
    m_job.Stop();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return m_done;
}

} // namespace

#ifdef _WIN32
// Die Grafikbibliothek (Dawn) braucht Microsofts Visual-C++-Laufzeit. Sie darf nicht beiliegen, fast jeder Spielerechner hat sie.
bool HaveVisualCpp() {
    for (const char* name : {"MSVCP140.dll", "MSVCP140_ATOMIC_WAIT.dll", "VCRUNTIME140.dll", "VCRUNTIME140_1.dll"}) {
        SDL_SharedObject* library = SDL_LoadObject(name);
        if (library != nullptr) { SDL_UnloadObject(library); continue; }
        const std::string quit = T("Beenden"), open = T("Seite öffnen"), text = T("Auf diesem Rechner fehlt die Visual-C++-Laufzeit von Microsoft (x64).\n\nBitte von der Microsoft-Seite laden, installieren und Zack & Wiki danach noch einmal starten.");
        const SDL_MessageBoxButtonData buttons[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, quit.c_str()}, {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, open.c_str()}};
        const SDL_MessageBoxData box = {SDL_MESSAGEBOX_WARNING, nullptr, "Zack & Wiki",
            text.c_str(),
            2, buttons, nullptr};
        int pressed = 0;
        if (SDL_ShowMessageBox(&box, &pressed) && pressed == 1) SDL_OpenURL("https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist");
        return false;
    }
    return true;
}
#endif

int main(int count, char** arguments) {
    const fs::path package = Path(SDL_GetBasePath());
    Place place = FindPlace();
    const std::string argument = count > 1 ? arguments[1] : "";
    if (argument == "--ordner") return std::printf("%s\n", Utf8(place.data).c_str()), 0;
    LoadTexts(package);
#ifdef _WIN32
    if (!HaveVisualCpp()) return 1;
#endif
    for (;;) {
        int state = 3;
        if (!place.missing) {
            // Die Pruefung ist schnell und braucht kein Fenster
            Job check;
            state = 1;
            if (check.Start({Utf8(package / "werkzeug" / (std::string("einrichtung") + kExe)), "--paket", Utf8(package), "--ziel", Utf8(place.data), "--sprache", g_language, "--pruefen"}))
                while (!check.Finished(state)) SDL_Delay(5);
            if (state != 0 && state != 3 && state != 4) {
                SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Zack & Wiki", check.error.c_str(), nullptr);
                std::fprintf(stderr, "%s\n", check.error.c_str());
                return 1;
            }
            if (state == 0) return RunGame(place.data);
        }
        Window window(package, place);
        if (!window.Run(state == 3, argument)) return 1;
        place = window.Chosen();
        Remember(place);
        if (window.Installed()) return RunGame(place.data);
    }
}
