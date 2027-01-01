// Plugin kopling bertahap untuk ETS2 (mouse/keyboard)
// Tahan TOMBOL_INJAK : kopling masuk cepat, lepas: kopling naik pelan
// Tahan TOMBOL_SETENGAH : kopling setengah
#include <windows.h>
#include <chrono>
#include <cstring>

#include "scssdk_input.h"
#include "eurotrucks2/scssdk_eut2.h"

#pragma comment(linker, "/EXPORT:scs_input_init")
#pragma comment(linker, "/EXPORT:scs_input_shutdown")

// ---- Pengaturan (silakan ubah) ----
const int TOMBOL_INJAK    = 'V';  // versi uji: pakai keyboard
const int TOMBOL_SETENGAH = 'B';
const float DETIK_INJAK = 0.15f;  // waktu dari 0% ke 100%
const float DETIK_LEPAS = 1.20f;  // waktu dari 100% ke 0%

static float kopling = 0.0f;
static bool sudahKirim = false;
static float terkirim = -1.0f;  // nilai terakhir yang dikirim ke game
static bool sebelumnyaDitekan = false;
static scs_log_t catat = nullptr;
static std::chrono::steady_clock::time_point terakhir;

static bool gameAktif()
{
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

static bool ditekan(int tombol)
{
    return gameAktif() && (GetAsyncKeyState(tombol) & 0x8000) != 0;
}

static void perbaruiKopling()
{
    const auto sekarang = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float>(sekarang - terakhir).count();
    terakhir = sekarang;
    if (dt > 0.1f) dt = 0.1f;  // hindari lompatan setelah loading/pause

    const bool injak = ditekan(TOMBOL_INJAK);
    if (injak != sebelumnyaDitekan && catat) {
        catat(SCS_LOG_TYPE_message, injak ? "Kopling ditekan" : "Kopling dilepas");
        sebelumnyaDitekan = injak;
    }

    float target = 0.0f;
    if (injak) target = 1.0f;
    else if (ditekan(TOMBOL_SETENGAH)) target = 0.5f;

    if (kopling < target) {
        kopling += dt / DETIK_INJAK;
        if (kopling > target) kopling = target;
    } else if (kopling > target) {
        kopling -= dt / DETIK_LEPAS;
        if (kopling < target) kopling = target;
    }
}

SCSAPI_RESULT padaEvent(scs_input_event_t *const event, const scs_u32_t flags,
                        const scs_context_t)
{
    if (flags & SCS_INPUT_EVENT_CALLBACK_FLAG_first_in_frame) {
        perbaruiKopling();
        sudahKirim = false;
    }
    if (flags & SCS_INPUT_EVENT_CALLBACK_FLAG_first_after_activation) terkirim = -1.0f;
    if (kopling == terkirim) return SCS_RESULT_not_found;  // tidak berubah, jangan kirim
    if (sudahKirim) return SCS_RESULT_not_found;

    event->input_index = 0;
    event->value_float.value = kopling;
    sudahKirim = true;
    terkirim = kopling;
    return SCS_RESULT_ok;
}

extern "C" SCSAPI_RESULT scs_input_init(const scs_u32_t version,
                                        const scs_input_init_params_t *const params)
{
    if (version != SCS_INPUT_VERSION_1_00) return SCS_RESULT_unsupported;

    const auto *p = static_cast<const scs_input_init_params_v100_t *>(params);
    if (strcmp(p->common.game_id, SCS_GAME_ID_EUT2) != 0) return SCS_RESULT_unsupported;

    static const scs_input_device_input_t daftarInput[] = {
        { "clutch", "Kopling", SCS_VALUE_TYPE_float }
    };

    scs_input_device_t perangkat = {};
    perangkat.name = "kopling_kbm";
    perangkat.display_name = "Kopling Keyboard Mouse";
    perangkat.type = SCS_INPUT_DEVICE_TYPE_semantical;
    perangkat.input_count = 1;
    perangkat.inputs = daftarInput;
    perangkat.input_event_callback = padaEvent;

    catat = p->common.log;
    terakhir = std::chrono::steady_clock::now();
    if (p->register_device(&perangkat) != SCS_RESULT_ok) return SCS_RESULT_generic_error;

    p->common.log(SCS_LOG_TYPE_message, "Plugin kopling aktif (versi 3)");
    return SCS_RESULT_ok;
}

extern "C" SCSAPI_VOID scs_input_shutdown(void)
{
    kopling = 0.0f;
}
