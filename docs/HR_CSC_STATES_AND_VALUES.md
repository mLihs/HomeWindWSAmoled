# HR- und CSC-States sowie übergebene Werte (HomeWindWSAmoled)

Übersicht der setzbaren States und Parameter für HR- und CSC-Widgets.

---

## HR (Heart Rate)

### States (`hr_state_t`)

| State | Wert | Bedeutung | Anzeige |
|-------|------|-----------|---------|
| `HR_NOT_CONFIGURATED` | 0 | Kein Sensor eingerichtet | "Add Sensors" |
| `HR_STATE_INACTIVE` | 1 | Eingerichtet, nicht verbunden | Name + "Disconnected" |
| `HR_STATE_ACTIVE` | 2 | Verbunden | Herz und BPM, Name darunter. `value == 0` zeigt dieselbe "Disconnected"-Darstellung |

Es gibt kein `HR_STATE_ERROR`.

### Funktion: `homewind_set_hr(state, sensor_name, value)`

| Parameter | Typ | Hinweise |
|-----------|-----|----------|
| **state** | `hr_state_t` | siehe Tabelle |
| **sensor_name** | `const char*` | Puffer 63 Zeichen plus Null; längere Namen werden abgeschnitten. `NULL` lässt den Namen |
| **value** | `uint16_t` | BPM. `0` wird gespeichert und bei `ACTIVE` als "Disconnected" gezeichnet |

### Weitere HR-Funktionen

- `homewind_set_hr_state(state)` – nur State setzen
- `homewind_set_hr_value(value)` – BPM setzen, auch `0`

### Beispiele

```c
homewind_set_hr(HR_NOT_CONFIGURATED, NULL, 0);       // "Add Sensors"
homewind_set_hr(HR_STATE_INACTIVE, "TickrFit", 0);   // Name + "Disconnected"
homewind_set_hr(HR_STATE_ACTIVE, "TickrFit", 129);   // Verbunden + Wert
homewind_set_hr_value(135);
```

---

## Leistung und Cadence (eigene Zeilen, seit 1.7.0)

`homewind_set_power_row(state, name, watts)` und `homewind_set_cadence_row(state, name, rpm)` mit `row_state_t`: `ROW_HIDDEN` (Zeile weg), `ROW_DISCONNECTED` ("Disconnected"), `ROW_ACTIVE` ("210 W" / "85 RPM").

Die CSC-API steuert die Cadence-Zeile.

### States (`csc_state_t`)

| State | Wert | Bedeutung | Anzeige |
|-------|------|-----------|---------|
| `CSC_NOT_CONFIGURATED` | 0 | Keine Quelle | Zeile ausgeblendet |
| `CSC_STATE_INACTIVE` | 1 | Eingerichtet, nicht verbunden | "Disconnected" |
| `CSC_STATE_ACTIVE` | 2 | Verbunden | Name + RPM |

Es gibt kein `CSC_STATE_ERROR`.

### Funktion: `homewind_set_csc(state, sensor_name, cadence)`

| Parameter | Typ | Hinweise |
|-----------|-----|----------|
| **state** | `csc_state_t` | siehe Tabelle |
| **sensor_name** | `const char*` | wie beim HR-Namen, max. 63 Zeichen; `NULL` lässt den Namen |
| **cadence** | `uint16_t` | RPM, auch `0` |

### Weitere Funktionen

- `homewind_set_csc_state(state)` – nur State
- `homewind_set_csc_cadence(cadence)` – nur RPM
- `homewind_set_csc_power(watts)` – seit 1.7.0 veraltet. Zeigt die Leistungszeile mit dem Namen der Cadence-Zeile. Stattdessen `homewind_set_power_row()`.

### Beispiele

```c
homewind_set_csc(CSC_NOT_CONFIGURATED, NULL, 0);     // Zeile aus
homewind_set_csc(CSC_STATE_INACTIVE, "Wahoo", 0);    // "Disconnected"
homewind_set_csc(CSC_STATE_ACTIVE, "Wahoo", 90);
homewind_set_cadence_row(ROW_ACTIVE, "Wahoo", 95);
homewind_set_power_row(ROW_ACTIVE, "Kickr", 210);    // "210 W"
homewind_set_power_row(ROW_HIDDEN, NULL, 0);
```

---

## Powersave-Anzeige

Im Powersave-Modus werden HR/CSC vereinfacht angezeigt:
- **ACTIVE**: Icon farbig + Wert
- **Sonst**: Icon grau + "--"
