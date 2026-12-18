#include "SandboxApplication.cpp"

#include <filesystem>
#include <utility>

int main(int argc, char** argv)
{
    std::filesystem::path projectFile;
    if (argc > 1 && argv[1] && *argv[1])
        projectFile = argv[1];
    SandboxApplication application(std::move(projectFile));
    return application.Run() ? 0 : 1;
}
