#pragma once

#include <span>
#include <vector>

namespace fk::dsp::analysis
{

/// Findet die Einschwinger einer Aufnahme (Schläge, Anschläge, Silbenanfänge): die Stellen, an
/// denen Warp-Marker sitzen und an denen Audio quantisiert wird. Offline.
///
/// Verfahren: Die Aufnahme wird in kurze Stücke (5 ms, alle 1,3 ms) zerlegt und je Stück die
/// Energie gemessen, mit betonten Höhen (ein Anschlag bringt zuerst Höhen, auch wenn darunter ein
/// Basston weiterklingt). Ein Einschwinger ist, wo die Energie in dB deutlich über dem Mittel der
/// letzten 10 ms liegt. Aus benachbarten Kandidaten gewinnt der stärkste; zwei Einschwinger
/// liegen mindestens 50 ms auseinander. Gemeldet wird nicht die Spitze, sondern der Beginn des
/// Anstiegs: dort muss der Marker sitzen, damit beim Verschieben nichts vom Anschlag abgeschnitten wird.
///
/// sensitivity 0 bis 1: 0 findet nur harte Schläge (ab 12 dB Anstieg), 1 auch weiche Einsätze (ab 3 dB).
/// Liefert Zeiten in Sekunden, aufsteigend. Nicht für den Audio-Thread: allokiert.
[[nodiscard]] std::vector<double>
detectOnsets (std::span<const float> mono, double sampleRate, float sensitivity = 0.5f);

} // namespace fk::dsp::analysis
