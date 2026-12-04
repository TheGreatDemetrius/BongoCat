#pragma once

#include <sal.h>

struct AppState;

// Process exit and the single ordered teardown path.
namespace Shutdown {

// Idempotent: repeated requests (menu, WM_CLOSE, WM_ENDSESSION) are ignored.
void Exit(_Inout_ AppState& state);

// WM_QUERYENDSESSION: persist the counter before Windows may end the session.
void OnQueryEndSession(_Inout_ AppState& state) noexcept;

// WM_ENDSESSION: `ending == false` means the shutdown was cancelled.
void OnEndSession(_Inout_ AppState& state, _In_ bool ending);

// WM_DESTROY: stops callbacks, saves state, releases frames, posts WM_QUIT.
void Finalize(_Inout_ AppState& state) noexcept;

} // namespace Shutdown
