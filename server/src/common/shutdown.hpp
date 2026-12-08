// Graceful shutdown: Ctrl+C (SIGINT) or SIGTERM ask the server to stop at the
// end of its current tick, instead of killing it mid-update.
#pragma once

namespace tf {

void install_shutdown_handlers();
bool shutdown_requested();
void request_shutdown();

}  // namespace tf
