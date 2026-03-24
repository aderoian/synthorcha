#ifndef __SYNTHORCHA_WEATHER_TOOL_H__
#define __SYNTHORCHA_WEATHER_TOOL_H__

#include "tool.h"

namespace synthorcha {
    class WeatherTool : public Tool {
    public:
        std::string name() const override { return "get_weather"; }
        std::string description() const override { return "Get the weather for a city"; }

        json schema() const override {
            return {
                    {"type", "object"},
                    {"properties", {{"city", {{"type", "string"}, {"description", "City name"}}}}},
                    {"required", {"city"}}
            };
        }

        std::string execute(const json& args) override {
            std::string city = args.value("city", "unknown");
            // Dummy implementation: Replace with API call if needed
            return "The weather in " + city + " is 15°C and cloudy.";
        }
    };
}

#endif /* __SYNTHORCHA_WEATHER_TOOL_H__ */