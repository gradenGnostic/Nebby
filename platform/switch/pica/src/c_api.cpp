// SPDX-License-Identifier: GPL-3.0-or-later
#include "nebby_pica.h"
#include "transfer_conversion.h"
#include "draw_conversion.h"
#include "fast/backends/gfx_deko3d.h"
#include "fast/backends/gfx_rendering_api.h"
#include <chrono>
#include "nebby_pica_profile.h"
#include "nebby_gpu_quarantine.h"
#include <exception>
#include <memory>
#include <string>

namespace Fast {
using WindowAcquireHook = void (*)(bool);
void SetWindowAcquireHook(WindowAcquireHook);
}
struct nebby_pica_backend {
    std::unique_ptr<Fast::GfxRenderingAPI> api;
    std::string error;
    bool initialized = false;
};
namespace {
nebby_pica_acquire_hook acquire_callback = nullptr;
void AcquireTrampoline(bool after) { if (acquire_callback) acquire_callback(after ? 1 : 0); }
bool RenderingHealthy(nebby_pica_backend* backend) {
    if (Fast::Deko3d::NebbyQuarantineHealthy()) return true;
    backend->error="GPU quarantine stopped: budget/coverage failure; resources held until shutdown";
    return false;
}
}
extern "C" {
nebby_pica_backend* nebby_pica_create(void) {
    try {
        auto backend = std::make_unique<nebby_pica_backend>();
        backend->api.reset(Fast::CreateDeko3dRenderingApi());
        return backend->api ? backend.release() : nullptr;
    } catch (...) { return nullptr; }
}
void nebby_pica_destroy(nebby_pica_backend* backend) { delete backend; }
const char* nebby_pica_name(nebby_pica_backend* backend) {
    return backend ? backend->api->GetName() : nullptr;
}
const char* nebby_pica_last_error(nebby_pica_backend* backend) {
    return backend ? backend->error.c_str() : "null backend";
}
int nebby_pica_initialize(nebby_pica_backend* backend) {
    if (!backend) return NEBBY_PICA_INVALID_ARGUMENT;
    if (backend->initialized) return NEBBY_PICA_OK;
    try {
        backend->api->Init();
        backend->initialized = true;
        backend->error.clear();
        return NEBBY_PICA_OK;
    } catch (const std::exception& error) { backend->error = error.what(); }
    catch (...) { backend->error = "unknown initialization exception"; }
    return NEBBY_PICA_BACKEND_ERROR;
}
int nebby_pica_submit_transfer(nebby_pica_backend* backend, const nebby_pica_transfer_v1* input) {
    if (!backend) return NEBBY_PICA_INVALID_ARGUMENT;
    if (!RenderingHealthy(backend)) return NEBBY_PICA_BACKEND_ERROR;
    Fast::Renderer3ds::PicaDisplayTransferView value;
    const int status = Nebby::SwitchPica::ConvertTransfer(input, value);
    if (status != NEBBY_PICA_OK) return status;
    if (!backend->initialized) return NEBBY_PICA_NOT_INITIALIZED;
    try {
        backend->error.clear();
        return backend->api->SubmitPicaDisplayTransfer(value, &backend->error)
                   ? NEBBY_PICA_OK : NEBBY_PICA_BACKEND_ERROR;
    } catch (const std::exception& error) { backend->error = error.what(); }
    catch (...) { backend->error = "unknown transfer exception"; }
    return NEBBY_PICA_BACKEND_ERROR;
}
int nebby_pica_submit_draw(nebby_pica_backend* backend, const nebby_pica_draw_v1* input) {
    if (!backend) return NEBBY_PICA_INVALID_ARGUMENT;
    if (!RenderingHealthy(backend)) return NEBBY_PICA_BACKEND_ERROR;
    try {
        const auto convertStart = std::chrono::steady_clock::now();
        Nebby::SwitchPica::ConvertedDraw converted;
        const int status = Nebby::SwitchPica::ConvertDraw(input, converted, backend->error);
        Fast::Deko3d::NebbyConvertNs += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - convertStart).count());
        if (status != NEBBY_PICA_OK) return status;
        if (!backend->initialized) {
            backend->error = "draw: backend is not initialized";
            return NEBBY_PICA_NOT_INITIALIZED;
        }
        const auto before = backend->api->GetNativePicaBackendStats().SkippedDraws;
        if (!backend->api->SubmitPicaDraw(converted.view, &backend->error))
            return NEBBY_PICA_BACKEND_ERROR;
        if (backend->api->GetNativePicaBackendStats().SkippedDraws != before) {
            backend->error = "draw: donor skipped submission (e.g. shader absent from pack or target unavailable)";
            return NEBBY_PICA_DRAW_SKIPPED;
        }
        return NEBBY_PICA_OK;
    } catch (const std::exception& error) { backend->error = error.what(); }
    catch (...) { backend->error = "unknown draw submission exception"; }
    return NEBBY_PICA_BACKEND_ERROR;
}
int nebby_pica_begin_frame(nebby_pica_backend* backend) {
    if (!backend || !backend->initialized) return NEBBY_PICA_NOT_INITIALIZED;
    if (!RenderingHealthy(backend)) return NEBBY_PICA_BACKEND_ERROR;
    try { backend->api->StartFrame(); return NEBBY_PICA_OK; }
    catch (const std::exception& error) { backend->error = error.what(); }
    catch (...) { backend->error = "unknown StartFrame exception"; }
    return NEBBY_PICA_BACKEND_ERROR;
}
int nebby_pica_has_active_frame(nebby_pica_backend* backend) {
    if (!backend || !backend->initialized) return 0;
    try { return backend->api->HasActiveFrame() ? 1 : 0; } catch (...) { return 0; }
}
int nebby_pica_end_frame(nebby_pica_backend* backend) {
    if (!backend || !backend->initialized) return NEBBY_PICA_NOT_INITIALIZED;
    if (!RenderingHealthy(backend)) return NEBBY_PICA_BACKEND_ERROR;
    try { backend->api->EndFrame(); return NEBBY_PICA_OK; }
    catch (const std::exception& error) { backend->error = error.what(); }
    catch (...) { backend->error = "unknown EndFrame exception"; }
    return NEBBY_PICA_BACKEND_ERROR;
}
int nebby_pica_finish_render(nebby_pica_backend* backend) {
    if (!backend || !backend->initialized) return NEBBY_PICA_NOT_INITIALIZED;
    if (!RenderingHealthy(backend)) return NEBBY_PICA_BACKEND_ERROR;
    try { backend->api->FinishRender(); return NEBBY_PICA_OK; }
    catch (const std::exception& error) { backend->error = error.what(); }
    catch (...) { backend->error = "unknown FinishRender exception"; }
    return NEBBY_PICA_BACKEND_ERROR;
}
int nebby_pica_submit_fill(nebby_pica_backend* backend, const nebby_pica_fill_v1* fill) {
    if (!backend || !backend->initialized) return NEBBY_PICA_NOT_INITIALIZED;
    if (!RenderingHealthy(backend)) return NEBBY_PICA_BACKEND_ERROR;
    if (!fill || fill->struct_size != sizeof(*fill) || fill->abi_version != 1)
        return NEBBY_PICA_INVALID_ARGUMENT;
    if (!fill->end_physical_address || fill->end_physical_address <= fill->start_physical_address)
        return NEBBY_PICA_INVALID_ARGUMENT;
    try {
        Fast::Renderer3ds::PicaMemoryFillView view{};
        view.RenderTargetNamespace = fill->render_target_namespace;
        view.StartPhysicalAddress = fill->start_physical_address;
        view.EndPhysicalAddress = fill->end_physical_address;
        view.Value = fill->value;
        view.Control = fill->control;
        backend->error.clear();
        return backend->api->SubmitPicaMemoryFill(view, &backend->error)
                   ? NEBBY_PICA_OK : NEBBY_PICA_BACKEND_ERROR;
    } catch (const std::exception& error) { backend->error = error.what(); }
    catch (...) { backend->error = "unknown fill exception"; }
    return NEBBY_PICA_BACKEND_ERROR;
}
void nebby_pica_set_acquire_hook(nebby_pica_acquire_hook hook) {
    acquire_callback = hook;
    Fast::SetWindowAcquireHook(hook ? AcquireTrampoline : nullptr);
}
nebby_pica_acquire_hook nebby_pica_get_acquire_hook(void) { return acquire_callback; }
int nebby_pica_oot_grass_enabled(void) { return 0; }
}
