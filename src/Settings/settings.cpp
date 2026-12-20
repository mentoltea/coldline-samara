#include "settings.h"

#include "definitions.h"
#include "runtime_paths.h"
#include "../../thirdparty/include/json.hpp"

#include <fstream>
#include <limits>

namespace {

int ReadInteger(const nlohmann::json& settings, const char* key, int fallback) {
    const auto value = settings.find(key);
    if (value == settings.end() || !value->is_number_integer()) return fallback;

    const auto number = value->get<double>();
    if (number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max()) {
        return fallback;
    }
    return static_cast<int>(number);
}

}

void LoadSettings(GameState& state) {
    const auto path = RuntimePath("settings.json");
    const auto settings = nlohmann::json::parse(std::ifstream(path), nullptr, false);
    if (!settings.is_object()) {
        std::cerr << "Cannot load settings from " << path << ": using defaults\n";
        return;
    }

    const auto fullscreen = settings.find("fullscreen");
    if (fullscreen != settings.end()) {
        if (fullscreen->is_boolean()) {
            state.fullscreen = fullscreen->get<bool>();
        } else if (fullscreen->is_number_integer()) {
            state.fullscreen = fullscreen->get<double>() != 0;
        }
    }

    state.WinX = ReadInteger(settings, "WinX", state.WinX);
    state.WinY = ReadInteger(settings, "WinY", state.WinY);
    state.WinXf = static_cast<float>(state.WinX);
    state.WinYf = static_cast<float>(state.WinY);
    state.MAX_REFLECTIONS = ReadInteger(settings, "MAX_REFLECTIONS", state.MAX_REFLECTIONS);
}
