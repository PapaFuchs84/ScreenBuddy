// © 2026 FuchsLabs
// FuchsLabs-Markenrichtlinie „Rute“ (gilt seit 25.12.2026): Farben der Richtlinie und die App-Farbe von ScreenBuddy.
// Hell/Dunkel-Rollen stehen in der Richtlinie; die App-Farbe (Kachel, Schweif, Aktion) ist die von ScreenBuddy.
#pragma once

#include "gfx.h"

namespace fl::brand {

// --- Rollen der Richtlinie, helles Design
inline constexpr Color GRUND{255, 255, 255};          // #FFFFFF
inline constexpr Color FLAECHE{243, 245, 249};        // #F3F5F9
inline constexpr Color LINIE{223, 227, 234};          // #DFE3EA Haarlinie
inline constexpr Color RAND{122, 131, 147};           // #7A8393 Rand von Bedienelementen
inline constexpr Color TEXT{22, 26, 35};              // #161A23
inline constexpr Color TEXT2{86, 94, 109};            // #565E6D Nebentext
inline constexpr Color OK{11, 122, 78};               // #0B7A4E
inline constexpr Color WARN{143, 90, 0};              // #8F5A00
inline constexpr Color FEHLER{199, 37, 43};           // #C7252B
// --- Rollen der Richtlinie, dunkles Design
inline constexpr Color GRUND_D{18, 21, 28};           // #12151C
inline constexpr Color FLAECHE_D{28, 33, 43};         // #1C212B
inline constexpr Color LINIE_D{49, 56, 70};           // #313846
inline constexpr Color RAND_D{133, 142, 159};         // #858E9F
inline constexpr Color TEXT_D{243, 245, 249};         // #F3F5F9
inline constexpr Color TEXT2_D{171, 179, 194};        // #ABB3C2
inline constexpr Color OK_D{95, 212, 156};            // #5FD49C
inline constexpr Color WARN_D{255, 192, 77};          // #FFC04D
inline constexpr Color FEHLER_D{255, 146, 146};       // #FF9292
// --- App-Farbe ScreenBuddy (aus der Kachelfarbe nach Abschnitt „Neue App“ abgeleitet)
inline constexpr Color KACHEL{0, 146, 171};           // #0092AB Kachel, App-Kopf
inline constexpr Color SCHWEIF{129, 218, 238};        // #81DAEE
inline constexpr Color AKTION{0, 121, 146};           // #007992 Knöpfe, Links (hell)
inline constexpr Color AKTION_D{65, 203, 229};        // #41CBE5 (dunkel)
inline constexpr Color AUF_AKTION_D{0, 31, 38};       // #001F26 Text auf Aktion (dunkel)
inline constexpr Color ZART{210, 238, 244};           // #D2EEF4 ausgewählte Flächen (hell)
inline constexpr Color AUF_ZART{3, 66, 77};           // #03424D
inline constexpr Color ZART_D{23, 56, 63};            // #17383F (dunkel)
inline constexpr Color AUF_ZART_D{193, 230, 238};     // #C1E6EE
// --- FuchsLabs-Marke (nur für das FuchsLabs-Zeichen, nie als Aktionsfarbe)
inline constexpr Color MARKE{250, 84, 28};            // #FA541C
inline constexpr Color MARKE_D{255, 107, 56};         // #FF6B38

// Bisherige Namen bleiben als Zuordnung auf die neuen Rollen bestehen, damit Themes und Renderer sie weiter nutzen können.
inline constexpr Color ORANGE = AKTION;       // früher Fuchs-Orange: Kopfzeile, Balken, Logo-Grund
inline constexpr Color GLUT = AKTION;         // früher Glut: Akzent als Schrift auf hellem Grund
inline constexpr Color CREME = GRUND;         // früher Creme: Hintergrund hell
inline constexpr Color SAND = FLAECHE;        // früher Sand: Karten hell
inline constexpr Color LINE = LINIE;
inline constexpr Color NAVY = TEXT;           // Schrift und Kontrast
inline constexpr Color NAVY_TIEF = GRUND_D;   // Hintergrund dunkel
inline constexpr Color NAVY_LINIE = LINIE_D;  // Haarlinie dunkel
inline constexpr Color NEBEL = TEXT2;
inline constexpr Color WHITE{255, 255, 255};

}  // namespace fl::brand
