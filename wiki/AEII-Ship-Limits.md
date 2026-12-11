# AEII – Schiffslimits und Crew-HUD

Die Befehle gelten während eines laufenden Spiels für das aktuelle Spielerschiff. Die Ausgangswerte stammen aus der Schiffsdefinition und den Blueprints. Eine Änderung gewährt weder Crew noch Reparaturen, Reaktorenergie oder Systemstufen. Ein neuer Durchlauf beginnt wieder mit den Ausgangswerten. Es gibt keine automatische Freischaltung nach einem bestimmten Sektor.

## Konsole

Bei aktivierter Hyperspace-Konsole die Taste `\` drücken und jeweils eine Zeile eingeben. Zahlen sind ganze Dezimalzahlen. Der Befehl meldet das Ergebnis im Spiel und in der Logdatei.

| Beispiel | Wirkung |
| --- | --- |
| `CREWLIMIT 12` | 12 belegbare Crew-Slots einschließlich der Kosten eigener Spezies |
| `SYSTEMLIMIT 10` | Bis zu zehn Hauptsysteme, sofern passende Räume vorhanden sind. Subsysteme bleiben separat. |
| `HULLLIMIT 40` | Maximale Hülle 40. Beim Senken werden überzählige Trefferpunkte abgeschnitten. |
| `REACTORLIMIT 40` | Erlaubt einen Ausbau bis 40. Gekaufte und verfügbare Energie bleiben erhalten. |
| `CREWPERPAGE 12` | Bis zu zwölf Crewboxen auf jeder HUD-Seite |
| `SYSTEMLEVELLIMIT engines 6` | Setzt die Upgrade-Grenze für die Triebwerke. |
| `RANDCREW 3` | Versucht bis zu drei Rekrutierungen und meldet die tatsächliche Zahl. |

Limits liegen zwischen 0 und 32767. Die Hülle muss mindestens 1 betragen. Für das HUD sind 1 bis 13 Zeilen möglich, damit die Stationsbuttons oberhalb des unteren HUD-Bereichs bleiben. Sehr große Kapazitäten sind für die Vanilla-Oberfläche unpraktisch. Eine Absenkung lässt installierte Systeme, bezahlte Ausbauten und die Besatzung bestehen. Zusätzliche Käufe sind erst unterhalb der Grenze möglich. Ungültig gewordene Vormerkungen im offenen Upgrade-Menü werden zurückgenommen und erstattet.

## Schiffsdefinition und Rekrutierung

```xml
<ships>
    <customShip>
        <crewLimit>12</crewLimit>
        <systemLimit>10</systemLimit>
        <crewPerPage>12</crewPerPage>
    </customShip>
    <customShip name="PLAYER_SHIP_HARD">
        <crewPerPage>10</crewPerPage>
    </customShip>
</ships>
```

Der namenlose Eintrag legt den Standard fest. Eine benannte Definition erbt ihn und kann ihn überschreiben. Ohne Angabe bleiben acht Zeilen und die bisherige Sonderregel für MIND_ORDER erhalten. Ungültige Werte werden mit einer Logmeldung verworfen. Die Zeilen beginnen bei y = 155 und haben 30 Pixel Abstand. Lebensbalken, Fähigkeiten, Tooltips und Eingaben verwenden die vorhandenen CrewBox-Objekte. Das separate Crew-Manifest behält sein Raster.

RANDCREW zieht aus konkreten Crew-Blueprints, verwendet die FTL-Namensgenerierung und überlässt die Darstellung der vorhandenen Erzeugungsroutine. Es prüft freie Raumplätze und die aktuellen Slotkosten. Ein fehlgeschlagener Kandidat wird aus dem Pool entfernt. Die Anzahl freier Plätze begrenzt auch kostenlose Rekrutierungen.

Die regulären Vanilla-Spezies und registrierte eigene Spezies mit positiver Blueprint-Rarität sind standardmäßig zugelassen. Hyperspace kennt kein universelles Kennzeichen für Questfiguren. Im bestehenden `<race>`-Eintrag einer eigenen Spezies kann daher `<randomRecruit>false</randomRecruit>` eine Spezialfigur ausschließen oder `<randomRecruit>true</randomRecruit>` eine reguläre Spezies mit Rarität 0 zulassen. Drohnen, nicht steuerbare, slotlose und nicht lebensfähige Definitionen bleiben gesperrt. Der Befehl erzeugt keine zeitbegrenzten Beschwörungen.

## Event-Aktionen

```xml
<event name="AEII_LIMITS_TEST">
    <text>Apply the ship limit changes.</text>
    <shipLimit name="crew" op="add">4</shipLimit>
    <shipLimit name="systems">10</shipLimit>
    <shipLimit name="hull" op="set">40</shipLimit>
    <shipLimit name="reactor" op="add">15</shipLimit>
    <shipLimit name="crewPerPage">12</shipLimit>
    <shipLimit name="systemLevel" system="engines" op="add">-1</shipLimit>
</event>
```

Als Test in eine separate Event-Datei des Mods einfügen und mit `LOADEVENT AEII_LIMITS_TEST` aufrufen. Die Aktionen laufen nach den normalen Ressourcen des Events in XML-Reihenfolge. Für eine Crewbelohnung mit zuvor erhöhtem Limit die Rekrutierung in ein Folgeevent legen. `set` ist der Standard. `add` erlaubt negative Änderungen. Bei einem ungültigen Zielwert bleibt der bisherige Wert bestehen. Beim Laden wird die Aktion nicht erneut ausgeführt.

## Lua

```lua
local limits = Hyperspace.AEIIShipLimits
local before = limits.Get("crew")
local err = limits.Set("crewPerPage", 12)
if err ~= "" then print(err) end
print(limits.Add("hull", 5))
print(limits.Add("system:engines", -1))
print(limits.RandomCrew(2))
```

Schlüssel sind `crew`, `systems`, `hull`, `reactor`, `crewPerPage` und `system:<interner Name>`. Get liefert bei Fehlern −1. Set und Add liefern bei Erfolg einen leeren String, sonst einen Fehlertext. RandomCrew liefert die hinzugefügte Zahl oder −1 bei ungültigem Aufruf. Während des Ladens sind Änderungen gesperrt.

## Systemstufen und Anzeigegrenzen

Das System muss auf dem Schiff vorgesehen sein. Für eigene Systeme gilt der registrierte Name, für den Temporal Manipulator `temporal`. Ein höheres Limit setzt einen passenden System-Blueprint mit ausreichendem `maxPower` und nichtnegativen Upgrade-Kosten für jede benötigte Stufe voraus. Für Mind Control und Temporal werden zusätzlich die vorhandenen Stufendefinitionen geprüft. Die Anzahl der zwischengespeicherten Leistungsbalken begrenzt die Anzeige. Eine neue Grenze erzeugt keine zusätzlichen Effekte oder Tooltip-Texte. Mods müssen die jeweiligen Werte und Texte bereitstellen und die Effekte im Spiel prüfen.

Die Reaktoranzeige verschiebt ihr Fenster von fünf Spalten. Fehlt ein expliziter Spaltenpreis, verwendet sie den konfigurierten Grundpreis und den Zuwachs. Die originale Schildanzeige hat vier Kreise. Bei dynamisch erweiterten Schilden begrenzt die Anzeige die sichtbaren Kreise während des Zeichnens. Die tatsächliche Schildstärke bleibt erhalten. Bei vielen Systemen oder Energiebalken können Elemente der Vanilla-Oberfläche überlappen. Wire UI und Texturen bleiben unverändert.

## Speicherformat und Prüfung

Die Laufzeitwerte gehören zur ShipManager-Erweiterung. Beim Speichern werden nur Überschreibungen im vorhandenen gezählten Variablenblock unter dem reservierten Präfix `__AEII_ship_limit_v1/` abgelegt. Auch Nullwerte werden gelesen. Fehlen diese Einträge, gelten die bisherigen Standardwerte. Beim Laden werden gespeicherte Werte erneut gegen die aktiven Definitionen geprüft. Ein Wechsel zu einem anderen Schiff erstellt eine eigene Konfiguration.

1. Ohne neue Tags ein Spiel starten und die bisherigen HUD-Seiten und Choice Types prüfen. Dann globale und schiffsspezifische Werte getrennt testen.
2. Mit `CREWPERPAGE 12` bei 8, 12, 13, 24 und 25 Mitgliedern jeweils 1, 1, 2, 2 und 3 Seiten erwarten. Auf der letzten Seite die Größe ändern, Crew umsortieren, entlassen und rekrutieren. Tooltip, Skill-Anzeige, Stationsbuttons und Auswahl prüfen.
3. RANDCREW bei leerem, teilweise besetztem und vollem Schiff sowie mit Kosten 0,5 und 2 prüfen. Bei belegten Räumen muss der Befehl enden.
4. Die übrigen Befehle aus der Tabelle ausführen. Zehn Hauptsysteme auf einem passenden Layout kaufen. Unter den Iststand absenken und weitere Käufe sowie Event-Upgrades prüfen. Fehlende Kosten, unbekannte Namen und ungültige Zahlen müssen eine Meldung liefern.
5. Mit erhöhten und abgesenkten Werten speichern und fortsetzen. Ausbaustände, aktuelle Hülle und alle Get-Ergebnisse vergleichen. Einen alten Spielstand und anschließend einen neuen Durchlauf prüfen.
6. Im Hyperspace-Testframework den Test `AEIIShipLimits` mit `NewGameSeeded` ausführen. Die unabhängigen Regeltests laufen mit `c++ -std=c++11 -I src/game/Ship tests/standalone/AEIILimitRules.cc -o aeii-rules` und anschließend `./aeii-rules`.

## Änderungsübersicht

| Bereich | Geänderte Dateien |
| --- | --- |
| Konfiguration und Lua | `Mod Files/data/hyperspace.xml`, `lua/modules/hyperspace.i` |
| Laden und Events | `src/Global.cpp`, `src/game/Gameplay/World/CustomEvents.cpp` und `.h` |
| Schiff und Crew in `src/game/Ship` | `CustomCrew.cpp` und `.h`, `CustomShips.cpp`, `ShipManager_Extend.h` |
| Systeme in `src/game/Ship/ShipSystems` | `CustomSuperShield.cpp`, `CustomSystems.cpp` und `.h`, `TemporalSystem.h` |
| Oberfläche in `src/game/UserInterface` | `CommandConsole.cpp`, `CustomCommandGui.cpp`, `CustomCrewManifest.cpp`, `CustomReactor.cpp`, `CustomShipSelect.cpp` und `.h`, `CustomStore.cpp`, `CustomUpgrades.cpp` und `.h` |

Neu sind `src/game/Ship/AEIILimitRules.h`, `src/game/Ship/AEIIShipLimits.h`, `src/game/Ship/AEIIShipLimits.cpp`, `src/game/Ship/legacy/AEIIShipLimits.cpp.legacy`, `tests/standalone/AEIILimitRules.cc`, `tests/unit/AEIIShipLimitsTest.cpp` und `wiki/AEII-Ship-Limits.md`. CMake erfasst die neuen Spielquellen über das bestehende rekursive Dateimuster. Die Legacy-Datei bewahrt ersetzte Codeabschnitte außerhalb des Builds auf.

## Lokaler Prüfstand

Die Kommando- und Rechenregeln sowie der öffentliche Header mit RapidXML wurden mit Zig C++ für Windows x86 und Linux x86-64 zu Objektdateien kompiliert. SWIG erzeugte isoliert die vier Lua-Wrapper. Die aktiven XML-Werte stimmen mit dem bisherigen Stand überein. Beide XML-Beispiele, die referenzierten Hook-Deklarationen für Windows und Linux sowie die Git-Differenz wurden geprüft.

Windows verweigerte den Start der Test-EXE. Die unveränderten C++-Regeltests liefen als WebAssembly unter Node.js mit WASI erfolgreich durch (Exitcode 0). Geprüft wurden alle sieben Befehlsformate, Fehleingaben, Seitenberechnungen, Slotkosten einschließlich Bruchteilen, Reaktorpreise und Upgrade-Mengen. Diese Tests enthalten keine Spielobjekte.

Die Projektkonfiguration stoppt in `cmake/GeneratedSources.cmake` bei fehlendem Lua-Interpreter. Es gibt keinen vollständigen Build und keinen Test im FTL-Prozess. Die oben beschriebenen Spieltests einschließlich alter Spielstände, tatsächlicher Crew-Erzeugung, zusätzlicher Systemeffekte und der bisherigen Choice Types sind offen.
