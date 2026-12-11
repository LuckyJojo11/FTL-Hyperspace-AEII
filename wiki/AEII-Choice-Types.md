# AEII Event-Choice-Types

## Konfiguration

`<choiceTypes>` steht direkt in `<FTL>` in `data/hyperspace.xml`.

```xml
<choiceTypes>
    <type color="#FFFFFF" valid="true">0</type>
    <type color="#969696" valid="false">1</type>
    <type color="#00C3FF" valid="true">2</type>
    <type color="#FF5555" valid="true">3</type>
    <type color="#55CC77" valid="true">4</type>
    <type color="#AA3333" valid="false">5</type>
</choiceTypes>
```

```xml
<choice type="3" req="slug" lvl="1" hidden="true">
    <text>[Slug Crew] Accept the dangerous challenge.</text>
    <event/>
</choice>
```

IDs sind nicht negative Dezimalzahlen. Führende Nullen werden ignoriert. Beliebig viele IDs ab 3 sind möglich. Eine spätere Definition derselben ID gewinnt. `color` akzeptiert `#RRGGBB` mit Groß- und Kleinbuchstaben. `valid` akzeptiert `true` und `false` ebenfalls unabhängig von der Groß- und Kleinschreibung.

| Type | Standardfarbe | Grundsätzlich auswählbar |
|---|---|---|
| 0 | Weiß, `#FFFFFF` | Ja |
| 1 | Grau, `#969696` | Nein |
| 2 | Cyan, `#00C3FF` | Ja |
| Ab 3 | Weiß, `#FFFFFF` | Ja, bei `valid="false"` nein |

Fehlende oder ungültige Attribute übernehmen die Tabellenwerte. Bei 0, 1 und 2 bleibt die Verfügbarkeit fest. Ungültige IDs in Definitionen werden übersprungen. Eine ungültige Choice-ID fällt auf Type 0 zurück. Bei einer gültigen, unbekannten ID gilt für die Darstellung die Farbe von Type 0. Warnungen erscheinen beim Parsen oder bei der ersten Verwendung einer unbekannten ID.

Ohne Definitionen behält FTL seine Standardfarben und berücksichtigt vorhandene `customChoiceColors`-Paletten. Ein `<choice>` ohne `type` bezieht seinen Zustand weiterhin aus dem nativen Dialogaufbau. Definierte Farben für 0, 1 und 2 überschreiben die entsprechende Grundfarbe solcher Choices. Bei fehlender Definition bleibt die entsprechende Legacy-Palette aus `<text color="…">` wirksam.

## Darstellung und Eingabe

1. Nicht erfüllte Requirements haben Vorrang. FTL entscheidet über Sichtbarkeit und verwendet für sichtbare deaktivierte Choices die Farbe von Type 1.
2. Ein expliziter Type 1 und zusätzliche Types mit `valid="false"` blockieren die Auswahl. Zusätzliche Types behalten dabei ihre eigene Farbe.
3. Auswählbare Choices mit explizitem Type verwenden beim Hover das native Gelb. Ohne expliziten Type bleibt eine vorhandene Legacy-Hoverfarbe wirksam.
4. Ansonsten gilt die explizite Type-Farbe oder bei unbekannter ID die Farbe von Type 0.
5. Ohne expliziten Type gilt die normale native Darstellung samt konfigurierten nativen Farben und Legacy-Fallback.

Die normalen Regeln für `req`, `lvl`, `max_lvl`, `hidden` und native Kostenprüfungen gelten weiterhin. `valid="true"` kann keine dieser Prüfungen aufheben.

## Testinstallation

1. Eine mit AEII gebaute Hyperspace-Version in einer Testinstallation verwenden. Das `<choiceTypes>`-Beispiel oben aktiv in `data/hyperspace.xml` einfügen. Es steht in der mitgelieferten Datei als Kommentar.
2. Den Inhalt von `tests/fixtures/AEII_CHOICE_TYPES_TEST.events.xml.append` über einen separaten Slipstream-Testmod als `data/events.xml.append` einspielen. Der Testmod benötigt kein eigenes `hyperspace.xml`.
3. Einen Spielstand mit aktiver Kommandozeile und einem Schiff mit Triebwerken starten. Die Konsole mit der für Hyperspace konfigurierten Taste öffnen und `LOADEVENT AEII_CHOICE_TYPES_TEST` eingeben.
4. Die Farben von Nummern und Text, den Umbruch, Hover, Scrollen und die Belohnungsanzeige prüfen. Type 1, Type 5 und sichtbare nicht erfüllte Requirements mit Maus und Nummerntasten prüfen. Jede erfolgreiche Auswahl einer gesperrten Zeile zeigt die Meldung `FAIL`.
5. Die erste rote Choice öffnet ein verschachteltes Event. Dort führt die grüne Choice über eine EventList zurück. Im Hauptdialog gibt es außerdem eine direkte Option zum erneuten Laden und eine zum Verlassen.
6. Für den Regressionstest die Konfiguration wieder entfernen oder durch `<choiceTypes/>` ersetzen und ein gewöhnliches Event mit Vanilla- und Blue-Choices sowie ein Event mit Legacy-Farbpalette vergleichen. Für die Priorität einen nativen Type mit anderer Farbe definieren und dieselbe Legacy-Choice erneut laden.

## Implementierung und Grenzen

Hyperspace führt die Type-ID in internen Metadaten des kopierbaren Choice-Textwerts durch EventTemplate, LocationEvent und geladene Events. Bei der Übersetzung bleibt die ID erhalten. Sobald der native Dialog aufgebaut ist, entfernt Hyperspace die Metadaten aus `ChoiceText.text` und bindet sie an die Ausgabezeilen des Dialogs. Code, der direkt auf die unbearbeiteten `LocationEvent::Choice.text.data`-Werte zugreift, kann die Metadaten sehen.

Die Farbe wird am nativen mehrzeiligen Schriftaufruf nach dem Präfix der automatischen Nummer gesetzt. Der Code verwendet FTLs Layout und blockiert die Eingabe über FTLs eigenen Disabled-Type innerhalb der nativen Eingabeaufrufe.

Bei Choice-Texten aus einer nativen Textliste (`<text load="…"/>`) behält FTL den Originalschlüssel für die Auswahl des Textes und verwendet den nativen Choice-Type. Hyperspace protokolliert beim Einlesen einer solchen Choice mit `type` eine Warnung. `<event load="…"/>` und EventLists zur Eventauswahl verwenden weiterhin die eigenen Choice-IDs ihrer geladenen Events.
