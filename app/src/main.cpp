#include "Application.hpp"

#include <string>

int main(int argc, char** argv) {
    bool smokeTest = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--smoke-test") {
            smokeTest = true;
        }
    }

    world_bubble::app::Application app;
    return app.run(smokeTest);
}
