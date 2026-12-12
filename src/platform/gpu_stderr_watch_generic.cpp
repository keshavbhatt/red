#include "platform/gpu_stderr_watch.h"

namespace red::platform {

// Non-Linux: no stderr redirection (the storm is a Linux/Wayland GPU issue).
GpuStderrWatch::GpuStderrWatch(QObject* parent)
    : QObject(parent)
{}

GpuStderrWatch::~GpuStderrWatch() = default;

bool GpuStderrWatch::install()
{
    return false;
}

void GpuStderrWatch::restoreStderr() {}

void GpuStderrWatch::readLoop() {}

} // namespace red::platform
