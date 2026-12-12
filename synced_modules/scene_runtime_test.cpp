#include "flg_scene_runtime.hpp"
#include <iostream>
#include <iomanip>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: scene_runtime_test scene.json\n";
        return 2;
    }

    try {
        const auto scene = flgLoadScene(argv[1]);

        std::cout << "FLG JSON SCENE RUNTIME\n";
        std::cout << "Scene: " << scene.name << "\n";
        std::cout << "Objects loaded: " << scene.objects.size() << "\n";

        for (const auto& object : scene.objects) {
            std::cout << "\nOBJECT: " << object.name << "\n";
            std::cout << "ID: " << object.id << "\n";
            std::cout << "Type: " << object.type << "\n";
            std::cout << "Visible: " << (object.visible ? "YES" : "NO") << "\n";

            std::cout << std::fixed << std::setprecision(2);
            std::cout << "Position: "
                      << object.position[0] << ", "
                      << object.position[1] << ", "
                      << object.position[2] << "\n";

            std::cout << "Rotation: "
                      << object.rotation[0] << ", "
                      << object.rotation[1] << ", "
                      << object.rotation[2] << "\n";

            std::cout << "Scale: "
                      << object.scale[0] << ", "
                      << object.scale[1] << ", "
                      << object.scale[2] << "\n";

            std::cout << "Material: " << object.material << "\n";
        }

        std::cout << "\nBUILD 15 JSON SCENE LOAD: PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "BUILD 15 ERROR: " << error.what() << "\n";
        return 1;
    }
}
