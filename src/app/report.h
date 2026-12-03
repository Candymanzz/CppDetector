#pragma once
#include "app.h"
namespace cd {
int runReport(App& app, const fs::path& output, int camera, int limit, bool injectDefect);
}
