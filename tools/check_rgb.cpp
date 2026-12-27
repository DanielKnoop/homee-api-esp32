// Exhaustive host check. Compare serialized decimal tokens against std::to_chars.
#include <charconv>
#include <cstdio>
#include "virtualHomee/nodeattributes.hpp"
#include "virtualHomee/homee_defines.h"

int main() {
    nodeAttributes color(CAAttributeTypeColor);
    color.setMaximumValue(0xffffff);
    JsonDocument doc;
    for (unsigned rgb = 0; rgb <= 0xffffff; ++rgb) {
        color.setCurrentValue(rgb);
        color.GetJSONObject(doc.to<JsonObject>());
        char actual[32], expected[32];
        auto end = std::to_chars(expected, expected + sizeof expected, rgb).ptr;
        size_t length = serializeJson(doc["current_value"], actual);
        if (doc.overflowed() || length != size_t(end - expected) ||
            std::memcmp(actual, expected, length) != 0) {
            std::fprintf(stderr, "RGB mismatch at #%06x\n", rgb);
            return 1;
        }
    }
    std::puts("16777216 RGB values passed");
}
