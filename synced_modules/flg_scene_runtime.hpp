#pragma once

#include <json/json.h>
#include <array>
#include <string>
#include <vector>
#include <fstream>
#include <stdexcept>

struct FlgRuntimeObject {
    std::string id;
    std::string name;
    std::string type;
    std::string material;
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{};
    bool visible = true;
};

struct FlgRuntimeScene {
    std::string name;
    std::vector<FlgRuntimeObject> objects;
};

inline std::array<float, 3> flgReadVec3(
    const Json::Value& value,
    const std::string& field
) {
    if (!value.isArray() || value.size() != 3)
        throw std::runtime_error("Invalid vec3: " + field);

    return {
        value[0].asFloat(),
        value[1].asFloat(),
        value[2].asFloat()
    };
}

inline FlgRuntimeScene flgLoadScene(const std::string& path) {
    std::ifstream input(path);
    if (!input)
        throw std::runtime_error("Cannot open scene: " + path);

    Json::Value root;
    Json::CharReaderBuilder builder;
    std::string errors;

    if (!Json::parseFromStream(builder, input, &root, &errors))
        throw std::runtime_error("Scene JSON error: " + errors);

    if (root["format"].asString() != "flgscene-1")
        throw std::runtime_error("Unsupported FLG scene format");

    if (!root["objects"].isArray())
        throw std::runtime_error("Scene objects array missing");

    FlgRuntimeScene scene;
    scene.name = root["name"].asString();

    for (const auto& item : root["objects"]) {
        FlgRuntimeObject object;

        object.id = item["id"].asString();
        object.name = item["name"].asString();
        object.type = item["type"].asString();
        object.material = item["material"].asString();
        object.visible = item.get("visible", true).asBool();

        object.position = flgReadVec3(item["position"], "position");
        object.rotation = flgReadVec3(item["rotation"], "rotation");
        object.scale = flgReadVec3(item["scale"], "scale");

        if (object.id.empty() || object.name.empty())
            throw std::runtime_error("Scene object identity missing");

        scene.objects.push_back(object);
    }

    return scene;
}
