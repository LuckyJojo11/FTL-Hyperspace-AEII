# AEII HUD-Layout-Editor

Der Editor verschiebt Gruppen des laufenden HUDs in logischen FTL-Pixeln auf der 1280 × 720 großen Spielfläche. Die Gruppen behalten ihre vorhandenen Texturen, Schriften, Animationen und die native Anordnung ihrer Unterelemente.

## Konsole

| Befehl | Wirkung |
| --- | --- |
| `HUDEDITOR` | Öffnet den Editor aus der Flugansicht eines laufenden Durchlaufs und pausiert das Spiel. |
| `HUDEDITOR CLOSE` | Schließt den Editor auch aus der Konsole im Editor heraus. |
| `HUDEDITOR STATUS` | Zeigt Layout, Ansicht, Eingabesperre, Konsole, Auswahl und Drag-Zustand an. |
| `HUDEDITOR DEBUG ON` / `HUDEDITOR DEBUG OFF` | Schaltet das Diagnoseprotokoll für die laufende FTL-Sitzung ein oder aus. |
| `HUDLAYOUT LIST` | Listet Layouts auf und markiert das aktive. Die vollständige Liste steht im Log. |
| `HUDLAYOUT AEII` | Aktiviert das Layout mit dem angegebenen Namen. Der Name darf Leerzeichen enthalten. |
| `HUDLAYOUT VANILLA` | Entfernt die Positionsüberschreibungen und verwendet die aktuellen Standardpositionen. |
| `HUDLAYOUT RELOAD` | Sucht erneut nach lokalen Exporten und lädt das aktive Layout aus seiner jeweiligen Quelle neu. |

Der Namensvergleich ignoriert Groß- und Kleinschreibung. Eine fehlende oder beschädigte Datei eines definierten Layouts führt zu einer Meldung und zum Vanilla-Layout. Ein unbekannter Befehlsname lässt das aktive Layout bestehen. Die Profildatei `active-layout` speichert die letzte Layoutwahl über Durchläufe und Spieldateien hinweg.

## Bedienung

| Eingabe | Wirkung |
| --- | --- |
| Maus über einem HUD-Element | Zeigt seinen Auswahlrahmen. |
| Linksklick auf ein Element oder einen Listeneintrag | Wählt das Element. Ausgeblendete Gruppen können über die Liste gewählt werden. |
| Klicken und ziehen | Verschiebt die Auswahl. |
| Umschaltklick | Fügt ein Element zur Auswahl hinzu oder entfernt es. |
| Pfeiltasten / Umschalt + Pfeiltasten | Verschiebt die Auswahl um einen bzw. zehn Pixel. |
| Klick auf X oder Y im Eigenschaftenfenster | Öffnet die Eingabe für den Versatz des primären Elements. Enter übernimmt. |
| Strg + Z / Strg + Y | Macht die letzte Änderung rückgängig oder wiederholt sie. Ein Ziehvorgang belegt einen Schritt. |
| Tab | Blendet Liste und Eigenschaften aus oder wieder ein. |
| Escape | Bricht eine Eingabe ab, schließt das Menü oder hebt die Auswahl auf. |
| Strg + Escape | Beendet den Editor sofort, auch bei geöffnetem Editor-Menü oder geöffneter Konsole. |
| Konfigurierte Konsolentaste | Öffnet oder schließt das Editor-Menü. |

Über **Zurück an Originalposition** wird der Versatz der Auswahl entfernt. Das Editor-Menü enthält **Bearbeitung fortsetzen**, **Layout speichern**, **Layout speichern unter …**, **Layout wechseln**, **Rückgängig**, **Wiederholen**, **Originallayout wiederherstellen**, **Änderungen verwerfen**, **Konsole öffnen** und **Editor verlassen**. Der sichtbare Button **Schließen** befindet sich oben rechts. Die Gesamtrücksetzung verlangt eine Bestätigung und lässt sich rückgängig machen. Beim Verwerfen wird der Zustand beim Öffnen wiederhergestellt. Bereits exportierte Dateien bleiben bestehen.

**Konsole öffnen** verwendet die reguläre Hyperspace-Eingabebox. Während sie geöffnet ist, erhält sie Texteingaben. Escape oder die konfigurierte Konsolentaste schließen die Eingabebox und kehren zum Editor-Menü zurück. Beim Verlassen des Editors wird die vorherige manuelle und automatische Pause wiederhergestellt. Falls kein Editor-Overlay gezeichnet werden kann, gibt der Editor die Eingabe automatisch frei. Der Notausgang **Strg + Escape** greift bereits bei der Ereignisweiterleitung.

Für eine Fehlerdiagnose zuerst `HUDEDITOR DEBUG ON` ausführen. Im Hyperspace-Log zeigt das Präfix `[AEII HUD input]` Ereignispfad, Tasten, Auswahl, Drag, Menü, Konsole und Pause. Die ersten zehn Mausbewegungen einer Sitzung werden bei aktivierter Diagnose einzeln protokolliert. Danach folgt bei fortlaufender Bewegung höchstens alle 750 ms eine Stichprobe. Die Ausgabe enthält Fenster- oder bereits logische Koordinaten, die HUD-Koordinaten, `MouseControl` vor und nach der Verarbeitung, das betroffene HUD-Element und den Dispatch-Pfad. Klicks werden einzeln protokolliert. Bei Bewegungen aus dem Roh-Dispatch enthält die Ausgabe auch die als Float gelesenen Payload-Werte zur Diagnose.

## XML für Hyperspace und Mods

Die drei Abschnitte stehen als direkte Kinder von `FTL` in `hyperspace.xml` oder werden über `hyperspace.xml.append` ergänzt.

```xml
<hudLayouts default="AEII">
    <layout name="AEII" file="hud.json"/>
    <layout name="Compact" file="hud_compact.json"/>
</hudLayouts>

<reactorDisplay maxBars="10"/>

<crewPage spacingX="20" spacingY="30" paddingX="0" paddingY="0">4+4+4</crewPage>
```

- **hudLayouts** registriert eindeutige Namen und zugehörige JSON-Dateien aus `data/` in den geladenen FTL-Ressourcen. Dateinamen bestehen aus Buchstaben, Ziffern, Leerzeichen, Bindestrichen oder Unterstrichen und enden auf `.json`. `Vanilla`, `List`, `Reload` und das Präfix `Local ` sind reserviert. Ohne Layoutwahl im Profil gilt der XML-Standard und ohne gültige Vorgabe gilt Vanilla.
- **reactorDisplay** zeigt standardmäßig höchstens **25** Balken. Zulässig sind **1–29** Balken. Bei mehr Kapazität zeigt der Renderer die Differenz als `+X`. Beispiel mit 40 Reaktorpunkten und Grenze 10: zehn Balken und `+30`. Die Obergrenze betrifft die Darstellung einschließlich Batteriebalken. Reaktorleistung, Energieverteilung, Farben, Texturen und Leitungen bleiben Teil der vorhandenen Mechanik. Die Gruppe `systems` verschiebt Balken und `+X` gemeinsam.
- **crewPage** konfiguriert das Crew-Manifest im Schiffsmenü. Die Summe bestimmt die Kapazität einer Seite. Unterstützte Beispiele sind `3+3+2`, `4+4+4`, `4+4+3+3` und `5+5+5`. Bis zu acht Zeilen mit je 1–12 Tafeln sind möglich. Abstände und Innenabstände akzeptieren 0–100 Pixel. Standardmäßig sind `spacingX="10"`, `spacingY="5"` und beide Innenabstände 0. Bei Platzmangel verringert der Editor zuerst die Abstände und skaliert anschließend Tafeln, Inhalt und Mauskoordinaten gemeinsam. Ohne `crewPage` greift die bisherige `3+3+2`-Anordnung mit ihren ursprünglichen Positionen. `crewPerPage` steuert weiterhin die separate Crew-Liste der Flugansicht.

Im konfigurierten Crew-Manifest erscheinen zusätzliche Seiten, sobald der belegte Kader die aktuelle Seitenkapazität überschreitet. Freie Plätze bleiben auf der letzten vorhandenen Seite bis zu ihrer Kapazität sichtbar. Die Pfeile erscheinen bei mehreren Seiten.

## JSON und Export

```json
{
    "format": "hyperspace-hud-layout",
    "version": 1,
    "elements": {
        "resources": {"x": 44, "y": 17},
        "buttons.hyperspace": {"x": -38, "y": -12},
        "buttons.settings": {"x": -20, "y": 0},
        "systems": {"x": 16, "y": -8}
    }
}
```

X und Y sind **Versätze** zur aktuell berechneten Standardposition. Fehlende Einträge haben den Versatz 0. Bei Untergruppen kommt der Versatz der übergeordneten Gruppe hinzu. Dadurch können neue Systeme oder zusätzliche Crewboxen weiterhin ihre vorgesehenen Plätze belegen. Unbekannte IDs werden beim Laden toleriert und können beim Export erhalten bleiben. Doppelte IDs, falsche Formatversionen, Koordinaten außerhalb von −1279 bis 1279 und Dateien über 1 MiB werden abgelehnt.

**Layout speichern** schreibt `hud.json` in `<FTL-Benutzerordner>/hud_layouts/` und zeigt den vollständigen Pfad an. **Layout speichern unter …** erlaubt dort einen anderen Dateinamen. Eine vorhandene Datei mit demselben Namen wird ersetzt. Exportierte Dateien erscheinen als `Local <Dateiname ohne .json>` und sind unabhängig voneinander ladbar. Der Benutzerordner stammt aus FTLs Profilverwaltung. Der Export funktioniert auch mit einem ursprünglich aus `ftl.dat` geladenen Layout.

Für einen Mod die exportierte Datei nach `data/hud.json` kopieren, in `data/hyperspace.xml.append` unter `hudLayouts` registrieren und den Mod patchen. Danach lässt sich das Layout über die Konsole oder das Editor-Menü aktivieren. Der Wechsel ersetzt sämtliche aktiven Positionsüberschreibungen durch die Einträge des gewählten Layouts.

## Bearbeitbare IDs

| ID | Element |
| --- | --- |
| `ship.status` | Spielerhülle, Hüllentext, Schilde einschließlich Super Shield, Ausweichen und Sauerstoff |
| `resources` | Gemeinsame Anzeige für Scrap, Treibstoff, Raketen und Drohnenteile einschließlich der Zahlen |
| `warnings.intruder` | Enterwarnung |
| `warnings.oxygen` | Sauerstoffwarnung |
| `warnings.hull` | Hüllenwarnung |
| `warnings.incoming` | Warnung vor Beschuss |
| `crew` | Crewboxen, Seitenpfeile und Stationsbuttons |
| `systems` | Haupt- und Subsysteme, Temporal, eigene Systeme, Waffen- und Drohnensteuerung, Reaktor und Leitungen |
| `buttons.jump` | Sprungschaltfläche einschließlich ihrer Statusanzeige |
| `buttons.ship` | Schiffsschaltfläche |
| `buttons.store` | Shopschaltfläche |
| `buttons.settings` | Einstellungen |
| `buttons.events` | Zusätzliche Eventbuttons unten rechts |
| `buttons.hyperspace` | Hyperspace-Lupe einschließlich Hintergrund, Icon, Eingabe und Tooltip |
| `buttons.autofire` | Kleine Autofire-Schaltfläche bei kurzen Waffenleisten |
| `enemy.status` | Gegnerstatus aus dem nativen Statusrenderer und Hyperspace-Hüllenwerte |

Ressourcen und Statusanzeigen bleiben Gruppen. Die Originalrenderer zeichnen mehrere Komponenten in einem Aufruf. Aus demselben Grund verschiebt `systems` die verbundenen Systemboxen mitsamt Wire UI als Einheit. Die Standard-Autofire-Schaltfläche bewegt sich mit der Waffensteuerung. Das Zielraster des gegnerischen Schiffs und sein Stencil-Rahmen bleiben an ihrer normalen Position. Für die Kombination aus hohem Systemlimit und rechts unten verschobenen Buttons fängt der Editor Überschneidungen mit den bekannten Subsystemboxen bei der Bearbeitung ab. Von Hand bearbeitete JSON-Dateien können weiterhin Überlagerungen erzeugen.

Linux x86 lässt `ship.status`, `resources` und `systems` an ihren Standardpositionen, da dort die zugehörigen Eingabe-Hooks fehlen. Die separate Sauerstoffwarnung hängt vom jeweiligen nativen Renderpfad ab. Der Editor bedient sich mit Maus und Tastatur. Touch-Layoutbearbeitung, Raster, Verankerung und ein Layoutwähler im allgemeinen Optionsfenster sind offen.

## Spieltest

1. Einen Flug ohne XML-Erweiterungen starten und bestehende HUD-Elemente, Choice Types und Konsolenbefehle prüfen. `HUDEDITOR` in einem pausierten und einem laufenden Spiel öffnen und wieder verlassen.
2. **Resources** ziehen und Scrap-Text und -Symbol vergleichen. Sprung, Schiffsmenü, Shop und Lupenbutton bewegen, anschließend Hover, Tooltip und Klick an neuer und alter Position prüfen. Die Lupe einzeln zurücksetzen. Das mit der Gruppe unten rechts und einem verschobenen Subsystembereich wiederholen.
3. Über die Elementliste eine ausgeblendete Warnung verschieben und das Auftreten der Warnung auslösen. Undo, Redo, Mehrfachauswahl, Reset mit Bestätigung und Verwerfen nach einem Export prüfen.
4. Eine Datei exportieren, als separates `Local`-Layout laden, in einen Mod patchen und aus den Ressourcen laden. Mit einer zweiten Datei, einer fehlenden Datei, einer beschädigten Datei und einer unbekannten ID wiederholen.
5. Crewgröße und `crewPerPage` im Flug ändern. Die vier `crewPage`-Beispiele getrennt im Crew-Manifest prüfen, einschließlich Teilzeilen, zweiter Seite, Umbenennen, Entlassen, Tooltips und Sortieren.
6. Reaktor mit weniger als zehn, genau zehn und mehr als zehn Balken prüfen. Batterie, Nebel, installierte Systeme und Sprünge testen. Neue Systeme, Waffen und Drohnen bei aktivem Layout hinzufügen. Die Werte für Crew, Hülle und Schilde über die bestehenden AEII-Befehle ändern.
7. Mauspositionen im Fenster und im Vollbild vergleichen. Einen Spielstand laden, das Schiff wechseln und das Profil erneut starten.
8. Den Editor im laufenden und im manuell pausierten Flug öffnen. Den sichtbaren Schließen-Button, **Editor verlassen**, **Strg + Escape** und `HUDEDITOR CLOSE` einzeln ausprobieren. Anschließend Crew auswählen, Pause umschalten und die normale Konsole öffnen.
9. Bei geöffnetem Editor die konfigurierte Konsolentaste drücken, **Konsole öffnen** wählen und `HUDEDITOR STATUS` eingeben. Die Konsole mit Escape schließen, einen zweiten Drag durchführen und den Notausgang während eines Drags testen.

## Reparatur der Eingabe und Darstellung

Der erste Editor verteilte die Eingabesperre auf einzelne `CApp`-Callbacks. Diese können durch Plattformpfade und andere Hooks umgangen werden. Der installierte Vorrang der Hooks ist bei ZHL anhand der Detour-Reihenfolge zu beurteilen. Außerdem konnte das Loslassen-Flag einer Mausbewegung einen Drag direkt abbrechen. Die Anzeige sammelte und verbrauchte ihre Geometrie im Cursor-Hook. Ein ausbleibender oder mehrfacher Aufruf konnte daher den Editor ohne brauchbare Auswahldaten zurücklassen. Die normale Tooltip-Ausgabe hatte keine ausdrückliche Editorsperre.

Die Reparatur behandelt FTL-Ereignisse über `CApp::OnEvent` und den bestehenden `CEvent::OnEvent`-Pfad. Tastatur und Klicks werden vor der Spielsteuerung abgefangen. Der aktuelle Mausbewegungspfad ist im nächsten Abschnitt beschrieben. MouseDown und MouseUp besitzen den Drag. Ein vollständiger Render-Frame veröffentlicht die HUD-Geometrie. Der Cursor- und der HUD-Renderpfad teilen sich eine Sperre gegen doppelte Ausgabe. Die Editoranzeige verwendet eigene Hover-Hinweise.

Geändert wurden `AEIIHudEditor.cpp`, `AEIIHudLayout.cpp` und `.h`, `src/game/Utilities/Input.cpp` sowie der Standalone-Test `tests/standalone/AEIIHudLayout.cc`. Neu sind `AEIIHudInputState.h` und die archivierten Eingabe- und Render-Hooks in `legacy/AEIIHudEditor-input.cpp.legacy`.

Die Standalone-Regressionen für Koordinatenskalierung, Drag-Freigabe, doppelte Renderaufrufe und den Render-Watchdog wurden zusammen mit den Crew-, Reaktor-, Undo/Redo- und JSON-Regeln für Windows x86 und Linux x86-64 kompiliert. Der Lauf unter WebAssembly endete mit Exitcode 0. Der separate Schiffslimit-Test endete ebenfalls mit Exitcode 0. Die lokale vollständige CMake-Konfiguration stoppt bei der Hook-Generierung am fehlenden Lua-Interpreter. Die Ausführung mit der nativen FTL-DLL auf den betroffenen Auflösungen und Plattformen bleibt zu prüfen. Insbesondere steht die Bestätigung aus, welcher native Pfad beim gemeldeten Softlock zuerst ausgefallen ist.

## Geänderte und neue Dateien

### Mausverarbeitung nach dem Softlock-Fix

Im gemeldeten Ingame-Test erschien das Overlay nach `RenderStatic`, der Notausgang funktionierte und der Mauszeiger blieb oben links. Der bisherige Pfad kopierte `MouseInputEvent.x` und `.y`, wandelte sie in Ganzzahlen um und schrieb die resultierende Position in `MouseControl`. Danach kehrte er zurück, bevor FTL das Ereignis normal verarbeiten konnte. Damit konnte ein Rohereignis mit ganzzahligem Ergebnis `(0,0)` die vorher im Editor gespeicherte Cursorposition überschreiben. Das alte Log zeigte erst die Ganzzahlen. Daraus geht weder hervor, welche Float-Werte das Ereignis enthielt, noch ob ein ABI-Unterschied beteiligt war.

Bewegungen passieren jetzt den regulären FTL-Dispatch über `CEvent::OnEvent` beziehungsweise `CApp::OnEvent`. Der Editor übernimmt Fensterkoordinaten aus `CApp::OnMouseMove` und rechnet sie einmal um. `CommandGui::MouseMove` liefert bereits logische Koordinaten. Falls der Dispatch keinen dieser Hooks erreicht, übernimmt der Editor anschließend die von FTL gesetzte `MouseControl`-Position. Verschachtelte Dispatch-Hooks liefern dieselbe Bewegung höchstens einmal. Rohe Klickereignisse werden anhand ihres Typs abgefangen und verwenden die aktuelle logische Editorposition. Direkte native Klick-Callbacks können die Position mitliefern. Liegen weder native Callback-Koordinaten noch eine bewegte `MouseControl`-Position vor, macht das Diagnoseprotokoll den tatsächlich erreichten Pfad sichtbar.

Die Buchstabentasten für Bearbeitung und Editor-Menü werden unabhängig von Groß- und Kleinschreibung erkannt. Das automatische Schließen bei ausbleibendem Editor-Rendering bleibt auch beim Raustabben wirksam.

Für den nächsten Spieltest mit `HUDEDITOR DEBUG ON` den Zeiger über mehrere HUD-Elemente bis in alle Fensterbereiche bewegen. Die protokollierten HUD-Koordinaten müssen dem sichtbaren Zeiger folgen. Danach in Fenster und Vollbild jeweils Hover, Auswahl, Ziehen, Loslassen, Strg+Z und Strg+Y prüfen. Zum Schluss das Editor-Menü mit der konfigurierten Konsolentaste öffnen, die Konsole öffnen und schließen und sowohl Strg+Escape als auch das Raustabben prüfen. Editor-Klicks dürfen dabei keine Spielaktionen auslösen.

Geändert wurden im UI-Verzeichnis `AEIIHudEditor.cpp`, `AEIIHudInputState.h` und `AEIIHudLayout.h` sowie `src/game/Utilities/Input.cpp`, `tests/standalone/AEIIHudLayout.cc` und diese Dokumentation. Der abgelöste Rohdatenpfad liegt in `src/game/UserInterface/legacy/AEIIHudEditor-raw-mouse.cpp.legacy`.

Die Standalone-Tests für verschachtelten Dispatch, einfaches Übernehmen der Bewegung, Koordinatenumrechnung, Drag-Freigabe und Buchstabentasten wurden mit den bisherigen HUD- und JSON-Regeln für Windows x86 und Linux x86-64 kompiliert. Der WebAssembly-Lauf und der separate Schiffslimit-Test endeten mit Exitcode 0. Die ZHL-Deklarationen für Windows, Linux x86/x86-64 und macOS wurden abgeglichen. In allen vier geprüften Headern deklarieren sie Maus-X, Maus-Y und Scroll als `float` und 20 Bytes Speicher für das Ereignis-Payload. Die tatsächlichen Nutzdaten des Windows-Ereignisses lassen sich erst im Spiel bestätigen. CMake stoppt lokal weiterhin am fehlenden Lua-Interpreter. Ein Ingame-Test des Maus-Fixes steht aus.

### Ursprünglicher Editor

| Bereich | Geänderte Dateien |
| --- | --- |
| Konfiguration und Eingabe | `Mod Files/data/hyperspace.xml`, `src/game/Utilities/Resources.cpp`, `src/game/Utilities/Input.cpp` |
| Flug-HUD | `CommandConsole.cpp`, `CustomCommandGui.cpp`, `CustomSpaceStatus.cpp`, `EventButtons.cpp`, `HullNumbers.cpp`, `MoreInfoButton.cpp`, `RenderReactorBar.cpp` und `.h` in `src/game/UserInterface/` |
| Crew-Manifest | `CustomCrewManifest.cpp` und `.h` in `src/game/UserInterface/` |
| System- und Waffenoberfläche | `src/game/Ship/ShipSystems/CustomSystems.cpp`, `src/game/Gameplay/CustomWeapons.cpp` |

Im UI-Verzeichnis sind `AEIIHudLayout.h`, `AEIIHudLayout.cpp`, `AEIIHudLayoutData.h`, `AEIIHudLayoutData.cpp`, `AEIIHudEditor.cpp`, `AEIIHudNative.cpp`, `AEIICrewPage.h`, `AEIICrewPage.cpp` und `legacy/AEIIHudLayout.cpp.legacy` neu. Hinzu kommen `tests/standalone/AEIIHudLayout.cc` und diese Dokumentation. CMake erfasst die Spielquellen über sein vorhandenes rekursives Dateimuster. Die Legacy-Auszüge liegen außerhalb des Builds.

## Technische Einbindung

Der Layoutmanager speichert die benannten Dateien und die aktuell aktiven Versätze. Der Editor hält Auswahl, Pause, Undo-Verlauf und den Sitzungssnapshot. Die Render-Hooks verwenden begrenzte GL-Transformationen. Eingabe-Hooks rechnen die Mauskoordinaten passend zum gerenderten Element zurück. Bei den nativen Menübuttons werden für die Dauer der Eingabeverarbeitung deren Hitboxen verschoben. Die Geometrie dynamischer HUD-Gruppen wird beim Zeichnen neu ermittelt.

## Prüfstand

- Die unabhängigen C++11-Regeln wurden für Windows x86 und Linux x86-64 kompiliert. Die Assertions für Crew-Manifest-Raster, Teilzeilen, Abstandsreduzierung, Skalierung, ungültige Zeilenvorgaben, Reaktorüberlauf und Undo/Redo einschließlich Sitzungsreset liefen unter WebAssembly mit Exitcode 0.
- Der JSON-Parser und die Testquelle wurden mit Boost-Headern für beide Plattformen zu Objektdateien kompiliert. Unter WebAssembly liefen auch JSON-Rundlauf, leeres Layout, unbekannte IDs, unzulässige Dateinamen und die Ablehnung fehlerhafter Eingaben mit Exitcode 0. Für die Exception-Behandlung verwendet dieser isolierte Test eine temporär gebaute WASI-C++-Laufzeit außerhalb des Repositorys.
- Das XML-Beispiel wurde geparst. Der Vergleich mit dem vorherigen Stand bestätigt dieselben aktiven XML-Werte. Die neuen Hook-Deklarationen wurden mit den ZHL-Dateien für Windows, Linux x86/x86-64 und macOS abgeglichen.
- Die vollständige CMake-Konfiguration stoppt bei der Hook-Generierung, weil kein Lua-Interpreter verfügbar ist. Die nativen HUD-Hooks, Darstellung, Klickbereiche, Dateischreibvorgänge im Spiel, Auflösungswechsel und Spielstandwechsel bleiben zur Spielprüfung offen.

## Eingabe- und Auswahlkorrekturen vom 15. Dezember 2026

Koordinatenfelder verwenden ein eigenes natives FTL-TextInput-Objekt. Zeichen kommen
über OnTextInput und die INPUT_TEXT-Ereignisse. Die bisherige Umrechnung von
SDLKey-Werten in Ziffern wurde durch diesen Weg ersetzt. Bearbeitungskommandos
verwenden OnTextEvent wie die Hyperspace-Konsole. Die Konsole behält ihr eigenes
TextInput-Objekt.

Die Felder ΔX und ΔY bearbeiten relative Offsets zur Standardposition. Das
Eigenschaftenfenster zeigt zusätzlich die absolute linke obere Ecke der erfassten
Hitbox, deren Breite und Höhe sowie den Sichtbarkeitsstatus. Bei gruppierten
Widgets beschreibt diese Ecke die gesamte Gruppe.

Strg+Linksklick ergänzt oder entfernt ein Element aus der Mehrfachauswahl.
Shift+Linksklick bleibt ebenfalls verfügbar. Ein Klick auf eine bestehende Auswahl
erhält diese für gemeinsames Ziehen. Bei überlappenden erfassten Widgets entscheidet
der zuletzt erfasste Renderaufruf. Hit-Test und Rahmen berücksichtigen Änderungen
der Offsets vor dem nächsten vollständig publizierten Frame.

Die Elementliste zeigt bis zu zwanzig Zeilen und scrollt mit dem Mausrad.
Ein gefüllter Punkt kennzeichnet ein aktuell erfasstes Element, ein leerer Punkt
ein momentan unsichtbares Element.

### Untere rechte Buttons und alte Layouts

Settings und Hyperspace verwenden jeweils ausschließlich ihren eigenen Offset.
Zusätzliche Event-Buttons unten rechts verwenden die ID buttons.events.
Beim Einlesen einer alten buttons.bottomRight-ID werden deren Offsets auf
buttons.settings, buttons.hyperspace und buttons.events übertragen.
Explizite Einzelwerte haben Vorrang. Die Gruppen-ID wird aus dem eingelesenen
Zustand entfernt. JSON-Version 1 und relative Offsetwerte bleiben erhalten.

### Stand der vollständigen Widget-Aufteilung

Die Registry enthält weiterhin die Gruppen ship.status, resources, crew, systems
und enemy.status. Ihre vollständige Aufteilung, getrennte Waffen- und Drohnenslots,
einzelne Systemleitungen, einklappbare Kategorien und ein Suchfeld sind offen.
Die nativen Statusrenderer zeichnen mehrere Komponenten gemeinsam. Für deren
Aufteilung müssen Rendering und Eingabe gemeinsam angepasst werden.
Das aktuelle Update erfüllt diesen Teil des gewünschten Widget-Umbaus noch nicht.

Die Änderung der Texteingabe und die Darstellung im Spiel müssen mit deutschem
Tastaturlayout, Nummernblock, Zwischenablage, Textauswahl und unterschiedlichen
Fenstermodi ingame geprüft werden. Der vollständige Fork-Build ist lokal durch
den fehlenden Lua-Interpreter für die Binding-Generierung blockiert.
