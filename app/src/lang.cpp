// OneFamily Companion - lightweight UI localization (English / Spanish)
#include "lang.h"

#include <string.h>
#include <orbis/SystemService.h>

// PS4 system language ids (SCE_SYSTEM_SERVICE_PARAM_ID_LANG)
#define OF_PARAM_ID_LANG           1
#define OF_SYSTEM_LANG_ENGLISH_US  1
#define OF_SYSTEM_LANG_ENGLISH_GB  18
#define OF_SYSTEM_LANG_SPANISH     3
#define OF_SYSTEM_LANG_SPANISH_LA  20

static AppLanguage s_lang = LANG_EN;

struct TrEntry { const char* en; const char* es; };

// ---------------------------------------------------------------------------
// Exact-match table. Keys must match the English text in the source exactly
// (printf format strings are translated before formatting).
// ---------------------------------------------------------------------------
static const TrEntry s_es[] = {
    // Header & sidebar
    { "No more console war - we are a family!", "¡Se acabó la guerra de consolas, somos una familia!" },
    { "Settings", "Ajustes" },
    { "Input Tester", "Probador" },
    { "Remap HID", "Remapear HID" },
    { "Info", "Info" },

    // Settings tab
    { "Stick Deadzone", "Zona muerta del stick" },
    { "Trigger Sensitivity", "Sensibilidad de gatillos" },
    { "Swap Bumpers & Triggers", "Intercambiar bumpers y gatillos" },
    { "Controller Vibration", "Vibración del control" },
    { "Switch Controller Layout", "Distribución de control Switch" },
    { "System Notifications", "Notificaciones del sistema" },
    { "Back / View Button", "Botón Back / View" },
    { "Touchpad Combo Modifier", "Modificador de combos del touchpad" },
    { "Adjust analog stick inner deadzone to counter stick drift.", "Ajusta la zona muerta interna para corregir el drift del stick." },
    { "Digital press activation threshold for analog triggers.", "Punto de activación digital de los gatillos analógicos." },
    { "Invert bumper (LB/RB) and trigger (LT/RT) functions.", "Intercambia las funciones de bumpers (LB/RB) y gatillos (LT/RT)." },
    { "Enable or disable controller rumble feedback.", "Activa o desactiva la vibración del control." },
    { "Positional (bottom=X) or by letter (A=Circle, B=Cross).", "Por posición (abajo=X) o por letra (A=Círculo, B=Cruz)." },
    { "Show or hide system pop-up notifications on connection.", "Muestra u oculta los avisos emergentes al conectar." },
    { "Choose action for Xbox View / Back or Switch Minus button.", "Elige la acción del botón View / Back de Xbox o Menos de Switch." },
    { "Modifier button for virtual touchpad combos (Deferred avoids menu).", "Botón modificador para los combos del touchpad (Diferido evita el menú)." },
    { "Save Settings", "Guardar ajustes" },
    { "Change", "Cambiar" },
    { "Save", "Guardar" },
    { "Exit", "Salir" },
    { "Settings saved to /data/onefamily/onefamily.ini", "Ajustes guardados en /data/onefamily/onefamily.ini" },

    // Option values
    { "Disabled", "Desactivado" },
    { "Enabled", "Activado" },
    { "Positional", "Por posición" },
    { "By Letter", "Por letra" },
    { "Share", "Share" },
    { "Touchpad Click", "Clic del touchpad" },
    { "Share (Deferred)", "Share (diferido)" },
    { "L3 Click", "Clic L3" },
    { "Safe Mode (10-Byte)", "Seguro (10 bytes)" },
    { "Extended (78-Byte)", "Extendido (78 bytes)" },
    { "Game Sync", "Según el juego" },
    { "Static Color", "Color fijo" },
    { "Battery Status", "Estado de batería" },
    { "Off", "Apagado" },
    { "PlayStation Blue", "Azul PlayStation" },
    { "Red", "Rojo" },
    { "Green", "Verde" },
    { "Purple", "Morado" },
    { "Cyan", "Cian" },
    { "White", "Blanco" },
    { "High", "Alto" },
    { "Medium", "Medio" },
    { "Low", "Bajo" },
    { "Standard / Off", "Estándar / Apagado" },
    { "Hair Trigger (Click)", "Gatillo sensible (clic)" },
    { "Continuous Resistance", "Resistencia continua" },
    { "Vibration / Bow", "Vibración / Arco" },
    { "End-Stop Resistance", "Resistencia al final" },
    { "Both (L2 + R2)", "Ambos (L2 + R2)" },
    { "R2 Only", "Solo R2" },
    { "L2 Only", "Solo L2" },
    { "Player Slot", "Según jugador" },
    { "All On", "Todos encendidos" },
    { "Default", "Normal" },
    { "0%% (Muted)", "0%% (silenciado)" },

    // Info tab
    { "Developer: ChiricoG - OneFamily Project", "Desarrollador: ChiricoG - Proyecto OneFamily" },
    { "Press [TRIANGLE] to download onefamily_companion.pkg into /data/pkg/", "Presiona [TRIÁNGULO] para descargar onefamily_companion.pkg en /data/pkg/" },
    { "Download size: ~8.5 MB - Package will be ready for GoldHEN Package Installer", "Tamaño: ~8.5 MB - El paquete quedará listo para el instalador de GoldHEN" },
    { "Downloading Update: %d%% (%llu MB / %llu MB)", "Descargando actualización: %d%% (%llu MB / %llu MB)" },
    { "Saving to /data/pkg/onefamily_companion.pkg.download...", "Guardando en /data/pkg/onefamily_companion.pkg.download..." },
    { "Download Complete! Update Package Saved", "¡Descarga completa! Paquete de actualización guardado" },
    { "Open PS4 Settings -> GoldHEN -> Package Installer and press (X) to install!", "Abre Ajustes de PS4 -> GoldHEN -> Package Installer y presiona (X) para instalar." },
    { "OneFamily Companion is Up to Date", "OneFamily Companion está actualizado" },
    { "Checking for Updates...", "Buscando actualizaciones..." },
    { "Connecting to GitHub Releases API...", "Conectando con GitHub..." },
    { "Online Update Service", "Servicio de actualización en línea" },
    { "Offline (no internet connection)", "Sin conexión (no hay internet)" },
    { "Supported Hardware & Connection", "Controles compatibles y conexión" },
    { "- Compatible with Xbox One, Series X|S, 360, Switch, PS3, Stadia & Generic HID.", "- Compatible con Xbox One, Series X|S, 360, Switch, PS3, Stadia y HID genéricos." },
    { "- Connect to any USB port on your PS4 console using a standard USB cable.", "- Conéctalo a cualquier puerto USB de la PS4 con un cable USB normal." },
    { "Virtual Pad Shortcuts & System Integration", "Atajos del control virtual e integración" },
    { "- Central Guide / Home: Always acts as native PS Button (tap = Home, hold = Quick Menu).", "- Guide / Home: funciona como botón PS (toque = Inicio, mantener = Menú rápido)." },
    { "- Shortcuts: Back + Start or Share + Up = Touchpad Click | Share + Down = PS Button.", "- Atajos: Back + Start o Share + Arriba = Clic touchpad | Share + Abajo = Botón PS." },
    { "Information & Help", "Información y ayuda" },
    { "Press [L1] / [R1] to navigate tabs", "Presiona [L1] / [R1] para cambiar de pestaña" },
    { "Download PKG", "Descargar PKG" },
    { "Reinstall Payload", "Reinstalar payload" },
    { "Tabs", "Pestañas" },

    // Setup / update guide
    { "Update & Startup Guide", "Guía de actualización e inicio" },
    { "All-in-One Setup & Startup Guide", "Guía de instalación e inicio" },
    { "OneFamily Update Completed", "Actualización de OneFamily completada" },
    { "OneFamily Installation Completed", "Instalación de OneFamily completada" },
    { "System payload and configuration successfully updated for GoldHEN:", "Payload y configuración actualizados correctamente para GoldHEN:" },
    { "System files and auto-boot successfully configured for GoldHEN:", "Archivos y arranque automático configurados correctamente para GoldHEN:" },
    { "[OK] Payload Updated:", "[OK] Payload:" },
    { "[OK] Payload File:", "[OK] Payload:" },
    { "Replaced with latest version (/data/payloads/onefamily.bin)", "Reemplazado por la última versión (/data/payloads/onefamily.bin)" },
    { "Installed to /data/payloads/onefamily.bin", "Instalado en /data/payloads/onefamily.bin" },
    { "[FAIL] Payload File:", "[ERROR] Payload:" },
    { "Failed to copy payload to /data/payloads/onefamily.bin", "No se pudo copiar el payload a /data/payloads/onefamily.bin" },
    { "[OK] Configuration:", "[OK] Configuración:" },
    { "Replaced /data/onefamily/onefamily.ini with latest version & defaults", "Se reemplazó /data/onefamily/onefamily.ini con valores predeterminados" },
    { "Initialized /data/onefamily/onefamily.ini with optimal settings", "Se creó /data/onefamily/onefamily.ini con ajustes óptimos" },
    { "[FAIL] Configuration:", "[ERROR] Configuración:" },
    { "Failed to create configuration file", "No se pudo crear el archivo de configuración" },
    { "[OK] Auto-Boot:", "[OK] Autoarranque:" },
    { "Verified in /data/GoldHEN/payloads.ini ([AutoRun])", "Verificado en /data/GoldHEN/payloads.ini ([AutoRun])" },
    { "Registered in /data/GoldHEN/payloads.ini ([AutoRun])", "Registrado en /data/GoldHEN/payloads.ini ([AutoRun])" },
    { "[FAIL] Auto-Boot:", "[ERROR] Autoarranque:" },
    { "Failed to register auto-boot entry in payloads.ini", "No se pudo registrar el arranque automático en payloads.ini" },
    { "Next Steps to apply the update:", "Pasos para aplicar la actualización:" },
    { "1. Restart your console (power off and reboot PS4).", "1. Reinicia la consola (apaga y vuelve a encender la PS4)." },
    { "2. GoldHEN will auto-launch OneFamily on boot (ensure Settings > PayLoader > Enable AutoRun is checked).", "2. GoldHEN iniciará OneFamily solo (revisa que Ajustes > PayLoader > Enable AutoRun esté marcado)." },
    { "3. All new controller features, fixes, and mappings are now active!", "3. ¡Las novedades, correcciones y mapeos ya están activos!" },
    { "4. Open OneFamily Companion anytime to tweak your configuration.", "4. Abre OneFamily Companion cuando quieras para cambiar la configuración." },
    { "Next Steps to activate your controller:", "Pasos para activar tu control:" },
    { "2. Run GoldHEN (ensure Settings > PayLoader > Enable AutoRun is checked).", "2. Carga GoldHEN (revisa que Ajustes > PayLoader > Enable AutoRun esté marcado)." },
    { "3. OneFamily will boot automatically in the background.", "3. OneFamily se iniciará solo en segundo plano." },
    { "4. Connect your controller via USB or wireless adapter and play!", "4. ¡Conecta tu control por USB o con su adaptador inalámbrico y a jugar!" },
    { "All-in-One Setup Complete", "Instalación completa" },
    { "OneFamily will boot automatically on every console restart", "OneFamily se iniciará solo cada vez que reinicies la consola" },
    { "Close & Exit", "Cerrar y salir" },

    // Input tester
    { "Pure Hardware Input Tester", "Probador de entradas" },
    { "Live raw stick telemetry, trigger threshold ranges, button state visualizer", "Lectura en vivo de sticks, gatillos y estado de los botones" },
    { "TEST MODE: ACTIVE", "MODO PRUEBA: ACTIVO" },
    { "Press R3 to return", "Presiona R3 para volver" },
    { "TEST MODE: OFF", "MODO PRUEBA: APAGADO" },
    { "Press R3 to isolate inputs", "Presiona R3 para aislar entradas" },
    { "Player %d %s", "Jugador %d %s" },
    { "(Active)", "(Activo)" },
    { "(Off)", "(Apagado)" },
    { "Slot switching locked (Test Mode active)", "Cambio de puesto bloqueado (modo prueba)" },
    { "Switch: [D-Pad Left / Right]", "Cambiar: [Cruceta izq. / der.]" },
    { "Slot %d (Player %d): Disconnected", "Puesto %d (Jugador %d): desconectado" },
    { "The Input Tester operates in pure hardware mode to isolate inputs per player slot.", "El probador lee el hardware directamente y separa las entradas por jugador." },
    { "No controller is currently active on Slot %d (Player %d).", "No hay ningún control activo en el puesto %d (Jugador %d)." },
    { "Press [D-Pad Left] / [D-Pad Right] to switch to another player slot,", "Presiona [Cruceta izq.] / [Cruceta der.] para cambiar de jugador," },
    { "or connect a DualSense (Bluetooth) / USB controller to assign it to this slot.", "o conecta un DualSense (Bluetooth) o un control USB para asignarlo aquí." },
    { "Input Tester - Slot %d (Player %d)", "Probador - Puesto %d (Jugador %d)" },
    { "Waiting for controller connection on this slot...", "Esperando que se conecte un control en este puesto..." },
    { "Switch Slot", "Cambiar" },
    { "Left Stick (LS / L3)", "Stick izquierdo (LS / L3)" },
    { "Right Stick (RS / R3)", "Stick derecho (RS / R3)" },
    { "Deadzone: %s (val: %d)", "Zona muerta: %s (valor: %d)" },
    { "L3 Click: %s", "Clic L3: %s" },
    { "R3 Click: %s", "Clic R3: %s" },
    { "PRESSED", "PRESIONADO" },
    { "Released", "Suelto" },
    { "Output: IDLE (In Deadzone)", "Salida: EN REPOSO (zona muerta)" },
    { "Output: ACTIVE INPUT", "Salida: ENTRADA ACTIVA" },
    { "Triggers & Bumpers (LT / RT / LB / RB)", "Gatillos y bumpers (LT / RT / LB / RB)" },
    { " [CLICK]", " [CLIC]" },
    { "Vibration Feedback Test", "Prueba de vibración" },
    { "Test Dual Vibration Motors", "Probar los dos motores" },
    { "Tests Left (heavy) and Right (light) motors", "Prueba el motor izquierdo (fuerte) y el derecho (suave)" },
    { "[TESTING] Left Motor (Heavy / Low Freq)...", "[PROBANDO] Motor izquierdo (fuerte)..." },
    { "[TESTING] Right Motor (Light / High Freq)...", "[PROBANDO] Motor derecho (suave)..." },
    { "[TESTING] Both Motors Active (Full Strength)...", "[PROBANDO] Ambos motores (máxima fuerza)..." },
    { "Stick Drift Auto-Calibration", "Calibración automática del drift" },
    { "Sampling rest drift: %d%%  (Max noise: %d)", "Midiendo drift en reposo: %d%%  (ruido máx.: %d)" },
    { "Drift: %d -> Recommended Deadzone: %s", "Drift: %d -> Zona muerta recomendada: %s" },
    { "Apply and save recommended deadzone", "Aplicar y guardar la zona muerta recomendada" },
    { "Analyze Stick Drift at Rest (3s)", "Analizar drift en reposo (3 s)" },
    { "Measures noise to compute optimal deadzone", "Mide el ruido para calcular la zona muerta ideal" },
    { "Test Mode Active - All inputs isolated, navigation locked", "Modo prueba activo - Entradas aisladas, navegación bloqueada" },
    { "Exit Test Mode", "Salir del modo prueba" },
    { "Pure hardware mode (isolated per-player inputs)", "Modo hardware (entradas separadas por jugador)" },
    { "Test Mode", "Probar" },
    { "Slot", "Puesto" },
    { "Rumble", "Vibrar" },
    { "Calib", "Calibrar" },
    { "Apply", "Aplicar" },

    // HID remap tab
    { "Generic HID: %s", "HID genérico: %s" },
    { "Player %d (%s)   •   Hardware: VID 0x%04X | PID 0x%04X   •   Profile: %04X_%04X.ini", "Jugador %d (%s)   •   Hardware: VID 0x%04X | PID 0x%04X   •   Perfil: %04X_%04X.ini" },
    { "Hardware: VID 0x%04X | PID 0x%04X   •   Buttons: %d   •   Profile: %04X_%04X.ini", "Hardware: VID 0x%04X | PID 0x%04X   •   Botones: %d   •   Perfil: %04X_%04X.ini" },
    { "Press R3 to test buttons", "Presiona R3 para probar botones" },
    { "None", "Ninguno" },
    { "Button %d", "Botón %d" },
    { "HID Input Test Mode Active", "Modo prueba HID activo" },
    { "UI actions are suspended. Press physical buttons to test their mapping live.", "Menú en pausa. Presiona los botones del control para ver su mapeo en vivo." },
    { "HID Button Remapping", "Remapeo de botones HID" },
    { "Live profile active in /data/onefamily/controllers/", "Perfil activo en /data/onefamily/controllers/" },
    { "Defaults", "Restaurar" },
    { "Reload", "Recargar" },
    { "Change Value", "Cambiar valor" },
    { "Cross", "Cruz" },
    { "Circle", "Círculo" },
    { "Square", "Cuadrado" },
    { "Triangle", "Triángulo" },
    { "L1 Bumper", "L1 (bumper)" },
    { "R1 Bumper", "R1 (bumper)" },
    { "L2 Trigger", "L2 (gatillo)" },
    { "R2 Trigger", "R2 (gatillo)" },
    { "Share / Create", "Share / Crear" },
    { "Options", "Options" },
    { "PS Button", "Botón PS" },
    { "R3 Click", "Clic R3" },

    // DualSense tab
    { "Lightbar Mode", "Modo de la barra de luz" },
    { "Lightbar Color", "Color de la barra de luz" },
    { "LED Brightness", "Brillo de los LED" },
    { "Adaptive Triggers", "Gatillos adaptativos" },
    { "Trigger Effect Target", "Gatillos con efecto" },
    { "Player Indicator LEDs", "LED de jugador" },
    { "Internal Speaker Volume", "Volumen del altavoz" },
    { "Mute Button Remap", "Remapear botón de silencio" },
    { "Bluetooth Stream Mode", "Modo de transmisión Bluetooth" },
    { "DualSense lightbar illumination behavior during gameplay.", "Cómo se ilumina la barra de luz del DualSense al jugar." },
    { "Static LED color (active when Lightbar Mode is Static Color).", "Color fijo (cuando el modo de la barra es Color fijo)." },
    { "Overall brightness intensity for lightbar and player LEDs.", "Brillo general de la barra de luz y de los LED de jugador." },
    { "Hardware adaptive trigger motor resistance preset.", "Resistencia de los motores de los gatillos adaptativos." },
    { "Apply adaptive trigger resistance to Both, R2 Only, or L2.", "Aplica la resistencia a ambos, solo a R2 o solo a L2." },
    { "White LEDs below the touchpad indicating assigned player slot.", "LED blancos bajo el touchpad con el número de jugador." },
    { "In-game audio volume for the DualSense internal speaker (0% - 100%).", "Volumen del audio del juego en el altavoz del DualSense (0% - 100%)." },
    { "Remap the physical microphone mute button to Touchpad Click.", "Convierte el botón de silencio en clic del touchpad." },
    { "Safe Mode (10-byte) avoids kernel packet drops; Extended (78-byte) enables BT triggers/gyro.", "Seguro (10 bytes) evita cortes; Extendido (78 bytes) activa gatillos y giroscopio." },
    { "DualSense (%d Active)", "DualSense (%d activos)" },
    { "DualSense Wireless", "DualSense inalámbrico" },
    { "Live Hardware Status via Bluetooth", "Estado en vivo por Bluetooth" },
    { "Unassigned User", "Usuario sin asignar" },
    { " [Chg]", " [Carg]" },
    { "Connected (Bluetooth 0x31)", "Conectado (Bluetooth 0x31)" },
    { "Connected (Safe Mode 0x01)", "Conectado (modo seguro 0x01)" },
    { "Status:", "Estado:" },
    { "Battery Level:", "Batería:" },
    { " [Charging]", " [Cargando]" },
    { "Power: Charging via USB", "Energía: cargando por USB" },
    { "Power: Operating on Internal Battery", "Energía: usando la batería interna" },
    { "Assigned Console User:", "Usuario asignado:" },
    { "Virtual Slot: %d (Player %d)", "Puesto virtual: %d (Jugador %d)" },
    { "Hardware Details:", "Detalles del hardware:" },
    { "Transport: Bluetooth 78-byte extended (CRC32)", "Transporte: Bluetooth extendido de 78 bytes (CRC32)" },
    { "Transport: Bluetooth 10-byte standard (Safe Mode)", "Transporte: Bluetooth estándar 10 bytes (seguro)" },
    { "Active Features: Motion (Gyro/Accel), Touchpad", "Funciones activas: movimiento (giroscopio), touchpad" },
    { "Active Features: Buttons, Sticks, D-Pad, Triggers", "Funciones activas: botones, sticks, cruceta, gatillos" },
    { "Force Feedback: Dual Motors + Trigger Effects", "Vibración: dos motores + efectos en gatillos" },
    { "Force Feedback: Disabled in Safe Mode (FW/config limit)", "Vibración: desactivada en modo seguro" },
    { "Subsystem: Ring-0 /dev/bt allowlist dynamic patch", "Subsistema: parche dinámico de /dev/bt (Ring-0)" },
    { "DualSense Wireless Controller", "Control inalámbrico DualSense" },

    // Toasts & updater status
    { "Settings saved & active!", "¡Ajustes guardados y activos!" },
    { "Deadzone auto-calibrated & saved!", "¡Zona muerta calibrada y guardada!" },
    { "DualSense settings saved & active!", "¡Ajustes del DualSense guardados y activos!" },
    { "Profile saved & active!", "¡Perfil guardado y activo!" },
    { "Defaults restored (press X to save)", "Valores predeterminados restaurados (presiona X para guardar)" },
    { "Profile reloaded from disk", "Perfil recargado" },
    { "Download started: onefamily_companion.pkg -> /data/pkg/", "Descarga iniciada: onefamily_companion.pkg -> /data/pkg/" },
    { "OneFamily reinstalled to /data/payloads/onefamily.bin", "OneFamily reinstalado en /data/payloads/onefamily.bin" },
    { "Checking for updates online...", "Buscando actualizaciones en línea..." },
    { "Offline (no network connection detected)", "Sin conexión (no se detectó red)" },
    { "Failed to query GitHub release", "No se pudo consultar GitHub" },
    { "Package downloaded to /data/pkg/onefamily_companion.pkg!", "¡Paquete descargado en /data/pkg/onefamily_companion.pkg!" },
    { "Download failed. Please check network/storage.", "La descarga falló. Revisa la red o el espacio libre." },
    { "Could not locate bundled onefamily.bin in /app0/assets/payload/", "No se encontró onefamily.bin en /app0/assets/payload/" },
    { "Failed to write payload to /data/payloads/onefamily.bin", "No se pudo escribir el payload en /data/payloads/onefamily.bin" },
};

// ---------------------------------------------------------------------------
// Strings built at runtime: "<prefix><value><suffix>".
// ---------------------------------------------------------------------------
struct TrAffix { const char* en_pre; const char* en_suf; const char* es_pre; const char* es_suf; };

static const TrAffix s_es_affix[] = {
    { "[   ", "   ]", "[   ", "   ]" },   // settings value selector: translate the inner value
    { "UPDATE: ", "", "ACTUALIZAR: ", "" },
    { "Version: ", "", "Versión: ", "" },
    { "New Update Available: ", "", "Nueva actualización disponible: ", "" },
    { "New update available: ", "", "Nueva actualización disponible: ", "" },
    { "You are running the latest version (", "). Checked online.", "Tienes la última versión (", "). Verificado en línea." },
    { "OneFamily Companion is up to date (", ")", "OneFamily Companion está actualizado (", ")" },
    { "Update available: ", "! Press L1/R1 to visit Info", "¡Actualización disponible: ", "! Ve a Info con L1/R1" },
    { "Downloading ", " PKG...", "Descargando ", " PKG..." },
    { "Live profile: ", "", "Perfil activo: ", "" },
};

static const char* lookup_exact(const char* en) {
    for (size_t i = 0; i < sizeof(s_es) / sizeof(s_es[0]); i++) {
        if (strcmp(s_es[i].en, en) == 0) return s_es[i].es;
    }
    return NULL;
}

void lang_init() {
    // Automatic language: Spanish when the console is set to Spanish (Spain / Latin America),
    // English for every other system language.
    int32_t sysLang = -1;
    s_lang = LANG_EN;
    if (sceSystemServiceParamGetInt(OF_PARAM_ID_LANG, &sysLang) == 0) {
        if (sysLang == OF_SYSTEM_LANG_SPANISH || sysLang == OF_SYSTEM_LANG_SPANISH_LA) {
            s_lang = LANG_ES;
        }
    }
}

void lang_set(AppLanguage lang) { s_lang = lang; }
AppLanguage lang_get() { return s_lang; }

const char* tr(const char* en) {
    if (!en) return "";
    if (s_lang == LANG_EN) return en;
    const char* es = lookup_exact(en);
    return es ? es : en;
}

std::string tr(const std::string& en) {
    if (s_lang == LANG_EN || en.empty()) return en;
    const char* es = lookup_exact(en.c_str());
    if (es) return std::string(es);

    for (size_t i = 0; i < sizeof(s_es_affix) / sizeof(s_es_affix[0]); i++) {
        const TrAffix& a = s_es_affix[i];
        size_t pl = strlen(a.en_pre), sl = strlen(a.en_suf);
        if (en.size() < pl + sl) continue;
        if (en.compare(0, pl, a.en_pre) != 0) continue;
        if (sl && en.compare(en.size() - sl, sl, a.en_suf) != 0) continue;
        std::string mid = en.substr(pl, en.size() - pl - sl);
        return std::string(a.es_pre) + tr(mid) + a.es_suf;
    }
    return en;
}

std::string lang_to_render(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size();) {
        unsigned char c = (unsigned char)in[i];
        uint32_t cp;
        size_t n;
        if (c < 0x80)                { cp = c; n = 1; }
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; }
        else                         { out += '?'; i++; continue; }
        if (i + n > in.size()) { out += '?'; break; }
        bool ok = true;
        for (size_t k = 1; k < n; k++) {
            unsigned char cc = (unsigned char)in[i + k];
            if ((cc & 0xC0) != 0x80) { ok = false; break; }
            cp = (cp << 6) | (cc & 0x3F);
        }
        if (!ok) { out += '?'; i++; continue; }
        i += n;
        if (cp == 0x2022) cp = 0xB7;          // bullet -> middle dot (renderer is single-byte)
        out += (cp < 0x100) ? (char)cp : '?';
    }
    return out;
}
