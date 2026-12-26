// © 2026 FuchsLabs
#include "i18n.h"

#include <regex>
#include <unordered_map>
#include <utility>
#include <vector>

#include "util.h"

namespace fl::i18n {

static std::string g_lang = "de";

void set_lang(const std::string& l) { g_lang = (l == "en") ? "en" : "de"; }
const std::string& lang() { return g_lang; }

static const std::unordered_map<std::string, std::string>& en() {
    static const std::unordered_map<std::string, std::string> m = {
        {"KI-Status","AI Status"}, {"Arbeitet","Working"}, {"Wartet","Waiting"}, {"Inaktiv","Idle"}, {"Aus","Off"},
        {"Claude Sitzung (ca.)", "Claude session (est.)"},
    {"Tokens Sitzung", "Session tokens"},
    {"Claude heute (ca.)","Claude today (est.)"}, {"Tool","Tool"}, {"Modell","Model"}, {"Kontext","Context"},
        {"Tokens heute","Tokens today"}, {"5 Stunden","5 hours"}, {"Woche","Week"}, {"Sitzungen","Sessions"},
        {"Keine lokalen Sitzungsdaten","No local session data"}, {"Daten nur lokal","Local data only"}, {"Keine Quelle","No source"}, {"Keine Sitzung","No session"}, {"Statuszeile","Status line"}, {"Hooks","Hooks"}, {"Stand vor","Updated"}, {"Stand","Updated"},
        {"Windows meldet keinen Touchscreen. USB-Touchkabel und Treiber prüfen.", "Windows reports no touchscreen. Check the USB touch cable and driver."},
        {"Die Windows-Touch-Einrichtung konnte nicht geöffnet werden.", "Windows touch setup could not be opened."},
        // Companion-App (Android)
        {"Kein Heimnetz gefunden (WLAN/LAN verbinden)", "No home network found (connect Wi-Fi/LAN)"},
        {"Ungültiger Port für die Companion-App", "Invalid port for the companion app"},
        {"TLS konnte nicht eingerichtet werden", "TLS could not be set up"},
        {"Der Companion-Server läuft nicht – Companion einschalten und speichern",
         "The companion server is not running – turn on Companion and save"},
        {"muss sich vom Port der Einstellungsseite unterscheiden (nie 8765)", "must differ from the settings page port (never 8765)"},
        {"Gerät nicht gefunden", "Device not found"},
        // Display: Titel, Kopf- und Fußzeilen, Hinweise
        {"Discord-Freunde", "Discord friends"},
        {"Freunde", "Friends"},
        {"Battlefield 6 · Rangliste", "Battlefield 6 · Leaderboard"},
        {"Blog-Updates", "Blog updates"},
        {"Fußball", "Football"},
        {"Nächstes Spiel", "Next match"}, {"Weitere Spiele", "Upcoming matches"},
        {"Läuft auf", "On TV"}, {"voraussichtlich", "expected"}, {"keine Angabe", "not available"},
        {"Tabelle", "Table"}, {"Ticker", "Ticker"}, {"LIVE", "LIVE"},
        {"Keine Spiele gefunden", "No matches found"}, {"Fußball-Favoriten in den Einstellungen wählen", "Choose football favourites in settings"},
        // Streaming-Neustarts (TMDB)
        {"Neu bei Streaming", "New on streaming"},
        {"Kein Key", "No key"},
        {"Keine Daten", "No data"},
        {"Nochmal tippen", "Tap again"},
        {"Nur Anzeige", "View only"},
        {"Lade Daten …", "Loading data …"},
        {"Keine Neustarts gefunden", "No new releases found"},
        {"TMDB-Key in den Einstellungen eintragen", "Enter the TMDB key in the settings"},
        {"Film", "Movie"},
        {"Serie", "Series"},
        {"Bitte zuerst den TMDB-Key eintragen", "Please enter the TMDB key first"},
        {"Ungültige Region (zwei Buchstaben, z. B. DE)", "Invalid region (two letters, e.g. DE)"},
        {"TMDB ist nicht erreichbar – Netzwerk prüfen", "TMDB is unreachable – check the network"},
        {"TMDB-Key ungültig", "TMDB key invalid"},
        {"TMDB-Limit erreicht – später erneut", "TMDB rate limit reached – try again later"},
        {"TMDB: unerwartete Antwort", "TMDB: unexpected response"},
        {"Keine Anbieter gewählt", "No providers selected"},
        {"Ungültiger TMDB-Key", "Invalid TMDB key"},
        {"Region als zwei Buchstaben erwartet (z. B. DE)", "Region expected as two letters (e.g. DE)"},
        {"Datenträger", "Drive"},
        {"Netzwerk", "Network"},
        {"Takt", "Clock"},
        {"Lüfter", "Fan"},
        {"belegt", "used"},
        {"ohne HWiNFO", "without HWiNFO"},
        {"Online", "Online"},
        {"Abwesend", "Away"},
        {"Bitte nicht stören", "Do not disturb"},
        {"Offline", "Offline"},
        {"Gerade ist niemand online", "Nobody is online right now"},
        {"Keine Verbindung zu Discord …", "No connection to Discord …"},
        {"Keine Spieler in config.toml", "No players set up"},
        {"Lade Battlefield-Profile …", "Loading Battlefield profiles …"},
        {"Rang unbekannt", "Rank unknown"},
        {"nicht gefunden", "not found"},
        {"Quelle gestört", "source unavailable"},
        {"Lade Feeds …", "Loading feeds …"},
        {"Keine Beiträge gefunden", "No posts found"},
        {"gerade eben", "just now"},
        {"Willkommen!", "Welcome!"},
        {"kein Netzwerk", "no network"},
        // Meldungen (Display und Einstellungsseite)
        {"Noch keine Konten verbunden – bitte in den Einstellungen einrichten",
         "No accounts connected yet – please set them up in the settings"},
        {"Verbindung zum Display verloren – wird erneut versucht", "Lost connection to the display – retrying"},
        {"Die Hersteller-App des Displays läuft und belegt den Anschluss",
         "The display's vendor app is running and blocking the port"},
        {"Display nicht gefunden – USB-Kabel und Anschluss prüfen", "Display not found – check the USB cable and port"},
        {"Display nicht erreichbar", "Display not reachable"},
        {"Bildschirm nicht gefunden", "Screen not found"},
        {"Kein zweiter Bildschirm angeschlossen", "No second screen connected"},
        {"Anzeigefenster konnte nicht geöffnet werden", "Could not open the display window"},
        {"Anzeigefenster ist geschlossen", "The display window is closed"},
        {"Verbinde mit Discord …", "Connecting to Discord …"},
        {"Kein Bot-Token – bitte in den Einstellungen eintragen", "No bot token – please enter it in the settings"},
        {"Der Bot ist auf keinem Server – bitte einladen (siehe Anleitung)",
         "The bot is not on any server – please invite it (see the guide)"},
        {"Discord verweigert den Zugriff: im Developer Portal beide „Intents“ einschalten",
         "Discord denied access: turn on both “Intents” in the Developer Portal"},
        {"Bot-Token ungültig – bitte in den Einstellungen neu eintragen",
         "Invalid bot token – please enter it again in the settings"},
        {"Keine Verbindung zu Discord", "No connection to Discord"},
        {"Steam: Schlüssel ungültig oder die Freundesliste im Profil ist nicht öffentlich",
         "Steam: invalid key, or the friends list in your profile is not public"},
        {"Steam: zu viele Abrufe, ich versuche es später wieder", "Steam: too many requests, trying again later"},
        {"Steam ist nicht erreichbar", "Steam is not reachable"},
        {"Steam: Profil nicht gefunden – bitte den Link aus der Adresszeile deines Profils einfügen",
         "Steam: profile not found – please paste the link from your profile's address bar"},
        {"Xbox: OpenXBL-Schlüssel ungültig", "Xbox: invalid OpenXBL key"},
        {"Xbox: Abruflimit von OpenXBL erreicht, ich versuche es später wieder",
         "Xbox: OpenXBL rate limit reached, trying again later"},
        {"OpenXBL ist nicht erreichbar", "OpenXBL is not reachable"},
        {"PlayStation ist nicht erreichbar", "PlayStation is not reachable"},
        {"PlayStation: zu viele Abrufe, ich versuche es später wieder", "PlayStation: too many requests, trying again later"},
        {"PlayStation: Anmeldung abgelaufen oder ungültig – bitte einen neuen NPSSO-Code holen",
         "PlayStation: sign-in expired or invalid – please fetch a new NPSSO code"},
        {"PlayStation: NPSSO-Code abgelaufen oder ungültig – bitte einen neuen holen",
         "PlayStation: NPSSO code expired or invalid – please fetch a new one"},
        {"PlayStation: Der NPSSO-Code ist ungültig (er hat 64 Zeichen)", "PlayStation: the NPSSO code is invalid (it has 64 characters)"},
        {"Name fehlt", "Name missing"},
        // Spotify
        {"Spotify ist nicht fertig eingerichtet", "Spotify is not fully set up"},
        {"Zuletzt gespielt", "Last played"},
        {"Letzter Titel: bitte in den Einstellungen neu bei Spotify anmelden", "Last track: please sign in to Spotify again in the settings"},
        {"Bei Spotify anmelden: Einstellungen › Spotify", "Sign in to Spotify: Settings › Spotify"},
        {"Verbinde mit Spotify …", "Connecting to Spotify …"},
        {"Spotify nicht erreichbar", "Spotify not reachable"},
        {"simuliert", "simulated"},
        {"Es läuft gerade nichts – Wiedergabe in Spotify starten", "Nothing is playing – start playback in Spotify"},
        {"Werbung", "Advertisement"},
        {"Spotify ist nicht erreichbar – Netzwerk prüfen", "Spotify is not reachable – check the network"},
        {"Spotify: Client-ID ungültig", "Spotify: client ID invalid"},
        {"Spotify: Anmeldung abgelaufen – bitte neu anmelden", "Spotify: sign-in expired – please sign in again"},
        {"Spotify: Zugriff verweigert – bitte neu anmelden", "Spotify: access denied – please sign in again"},
        {"Spotify: unerwartete Antwort", "Spotify: unexpected reply"},
        {"Spotify bremst die Abfragen – kurze Pause", "Spotify is rate-limiting requests – short pause"},
        {"Steuern braucht Spotify Premium", "Controlling playback needs Spotify Premium"},
        {"Kein aktives Spotify-Gerät – Wiedergabe in Spotify starten", "No active Spotify device – start playback in Spotify"},
        {"Bitte zuerst die Client-ID eintragen und speichern", "Please enter the client ID and save first"},
        {"Anmeldung abgelaufen oder ungültig – bitte erneut anmelden", "Sign-in expired or invalid – please sign in again"},
        {"Zugriff abgelehnt", "Access denied"},
        {"Anmeldung abgebrochen", "Sign-in cancelled"},
        {"Spotify ist in ScreenBuddy nicht eingeschaltet", "Spotify is not turned on in ScreenBuddy"},
        // Home Assistant
        {"Nicht verfügbar", "Unavailable"},
        {"Keine Entitäten eingetragen", "No entities set up"},
        {"Lade Home Assistant …", "Loading Home Assistant …"},
        {"Home Assistant ist nicht erreichbar – Adresse und Netzwerk prüfen", "Home Assistant is not reachable – check the address and network"},
        {"Home Assistant: Token ungültig oder abgelaufen", "Home Assistant: token invalid or expired"},
        {"Home Assistant: Adresse stimmt nicht (keine API gefunden)", "Home Assistant: wrong address (no API found)"},
        {"Home Assistant: unerwartete Antwort", "Home Assistant: unexpected reply"},
        {"Home Assistant ist nicht fertig eingerichtet", "Home Assistant is not fully set up"},
        {"Bitte zuerst die Adresse von Home Assistant eintragen", "Please enter the Home Assistant address first"},
        {"Bitte zuerst das Zugriffstoken eintragen", "Please enter the access token first"},
        {"Spieler nicht gefunden", "Player not found"},
        {"Spieler nicht gefunden. In BF6 die Datenfreigabe prüfen.", "Player not found. Check data sharing in BF6."},
        {"Adresse fehlt", "Address missing"},
        {"Kein Feed gefunden", "No feed found"},
        {"Ungültige oder unsichere Adresse", "Invalid or unsafe address"},
        {"Bitte zuerst den Schlüssel eintragen", "Please enter the key first"},
        {"Bitte den Link zu deinem Steam-Profil eintragen", "Please enter the link to your Steam profile"},
        {"Konnte die Hersteller-App nicht beenden", "Could not close the vendor app"},
        {"Die Windows-Abfrage wurde abgelehnt", "The Windows prompt was declined"},
        {"Ja/Nein erwartet", "yes/no expected"},
        {"Liste erwartet", "list expected"},
        {"Zahl erwartet", "number expected"},
        {"Farbe als #RRGGBB erwartet", "colour expected as #RRGGBB"},
        // Beispieldaten (--demo, Vorschaubilder)
        {"gleich zurück", "back soon"},
        {"Tippfehler", "Typo"},
        {"Beispiel-Blog", "Example blog"},
        {"Noch ein Blog", "Another blog"},
        {"Ein kurzer Titel für die Vorschau", "A short title for the preview"},
        {"Zweiter Beitrag mit etwas längerem Titel, der umbricht", "Second post with a slightly longer title that wraps"},
        // Infobereich
        {"Einstellungen öffnen", "Open settings"},
        {"Anleitung öffnen", "Open guide"},
        {"Neu starten", "Restart"},
        {"Beenden", "Quit"},
        // Installer
        {"Update auf Version ", "Update to version "},
        {"Installation · Version ", "Setup · version "},
        {"Update", "Update"},
        {"Installation", "Setup"},
        {"Die App wird für dein Benutzerkonto installiert (keine Administratorrechte nötig):",
         "The app is installed for your user account (no administrator rights needed):"},
        {"Mit Windows starten (nur das ScreenBuddy-Symbol im Infobereich)", "Start with Windows (just the ScreenBuddy icon in the tray)"},
        {"Eintrag im Startmenü", "Start menu entry"},
        {"Alte Version 1.x stilllegen (Einstellungen werden übernommen)", "Retire old version 1.x (settings are kept)"},
        {"Abbrechen", "Cancel"},
        {"Installieren", "Install"},
        {"Aktualisieren", "Update"},
        {"Schließen", "Close"},
        {"Wird installiert …", "Installing …"},
        {"Laufende App wird beendet …", "Closing the running app …"},
        {"Dateien werden kopiert …", "Copying files …"},
        {"Verknüpfungen werden angelegt …", "Creating shortcuts …"},
        {"Fertig! Die App startet jetzt.", "Done! The app is starting now."},
        {"Kopieren fehlgeschlagen", "Copying failed"},
        {"Installationsordner konnte nicht angelegt werden", "Could not create the installation folder"},
        {"Vorhandene Einstellungen konnten nicht übernommen werden", "Could not migrate the existing settings"},
        {"Einstellungen konnten vor der Installation nicht gesichert werden", "Could not back up the settings before installation"},
        {"Die laufende App ließ sich nicht beenden. Bitte über das ScreenBuddy-Symbol beenden und erneut versuchen.",
         "Could not close the running app. Please quit it via the ScreenBuddy icon and try again."},
        {"ScreenBuddy entfernen?", "Remove ScreenBuddy?"},
        {"Die App wird beendet und vom PC entfernt.", "The app will be closed and removed from this PC."},
        {"Auch Einstellungen und Zugangsdaten löschen", "Also delete settings and access keys"},
    };
    return m;
}

// Muster für zusammengesetzte Texte; Reihenfolge zählt (std::regex auf UTF-8-Bytes: die Muster enthalten
// Umlaute nur als feste Zeichenfolgen, (.+) und (\S+) greifen ganze Bytes, das passt für UTF-8)
static const std::vector<std::pair<std::regex, std::string>>& patterns() {
    static const std::vector<std::pair<std::regex, std::string>> p = [] {
        std::vector<std::pair<const char*, const char*>> raw = {
            {R"(^Spielt (.+)$)", "Playing $1"},
            {R"(^Streamt (.+)$)", "Streaming $1"},
            {R"(^Hört (.+)$)", "Listening to $1"},
            {R"(^Schaut (.+)$)", "Watching $1"},
            {R"(^Tritt an in (.+)$)", "Competing in $1"},
            {R"(^Seite (\d+)/(\d+)(.*)$)", "Page $1/$2$3"},
            {R"(^Stand (\d+:\d+)$)", "Updated $1"},
    {R"(^Stand (\d+\.\d+\.)$)", "Updated $1"},
            {R"(^Rang (\S+)(.*)$)", "Rank $1$2"},
            {R"(^(\d+) % Siege$)", "$1 % wins"},
            {R"(^(\d+) Spieler$)", "$1 players"},
            {R"(^vor (\d+) min$)", "$1 min ago"},
            {R"(^vor (\d+) h$)", "$1 h ago"},
            {R"(^vor (\d+) Tagen$)", "$1 days ago"},
            {R"(^(\d+) Server$)", "$1 servers"},
            {R"(^(\d+) Entitäten$)", "$1 entities"},
            {R"(^TMDB antwortet mit Fehler (\d+)$)", "TMDB replied with error $1"},
            {R"(^Home Assistant antwortet mit Fehler (\d+)$)", "Home Assistant replied with error $1"},
            {R"(^Home Assistant: Entität (\S+) nicht gefunden$)", "Home Assistant: entity $1 not found"},
            {R"(^(\d+) Freunde, (\d+) online$)", "$1 friends, $2 online"},
            {R"(^Steam antwortet mit Fehler (\d+)$)", "Steam replied with error $1"},
            {R"(^OpenXBL antwortet mit Fehler (\d+)$)", "OpenXBL replied with error $1"},
            {R"(^(\w+): unerwarteter Fehler$)", "$1: unexpected error"},
            {R"(^erlaubt: (.+)$)", "allowed: $1"},
            {R"(^Companion-Port (\d+) ist belegt$)", "Companion port $1 is in use"},
            {R"(^Zu viele Fehlversuche – Kopplung in (\d+) Min\. wieder möglich$)", "Too many failed attempts – pairing possible again in $1 min"},
            {R"(^(.+) – Bildschirm in den Einstellungen prüfen$)", "$1 – check the screen in the settings"},
            {R"(^Öffne die Einstellungen über das ScreenBuddy-Symbol im Infobereich\. Lokale Adresse: (.+)$)",
             "Open settings via the ScreenBuddy icon in the notification area. Local address: $1"},
        };
        std::vector<std::pair<std::regex, std::string>> out;
        for (auto& [rx, rep] : raw) out.emplace_back(std::regex(rx), rep);
        return out;
    }();
    return p;
}

static std::string translate(const std::string& text) {
    if (text.empty()) return text;
    auto& m = en();
    if (auto it = m.find(text); it != m.end()) return it->second;
    if (text.find(" · ") != std::string::npos) {  // z. B. „Spielt X · 42 min“, „Fehler · Fehler“
        auto parts = split(text, " · ");
        std::vector<std::string> out;
        bool changed = false;
        for (auto& p : parts) {
            out.push_back(translate(p));
            changed |= out.back() != p;
        }
        if (changed) return join(out, " · ");
    }
    for (auto& [rx, rep] : patterns())
        if (std::regex_match(text, rx)) return std::regex_replace(text, rx, rep);
    if (auto i = text.find(": "); i != std::string::npos) {  // „display.port: erlaubt: …“
        std::string head = text.substr(0, i), rest = text.substr(i + 2);
        if (head.find('.') != std::string::npos && head.find(' ') == std::string::npos) return head + ": " + translate(rest);
    }
    return text;
}

std::string tr(const std::string& text) {
    if (g_lang == "de") return text;
    // Pages draw the same strings every frame; values not in the dictionary would otherwise run
    // through all regex patterns again each time. translate() is deterministic, so a bounded
    // per-thread memo is exact.
    thread_local std::unordered_map<std::string, std::string> memo;
    if (auto it = memo.find(text); it != memo.end()) return it->second;
    std::string out = translate(text);
    if (memo.size() >= 4096) memo.clear();
    memo.emplace(text, out);
    return out;
}
std::string to_english(const std::string& text) { return translate(text); }

}  // namespace fl::i18n
