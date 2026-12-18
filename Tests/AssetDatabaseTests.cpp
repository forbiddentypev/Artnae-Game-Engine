#include <Assets/Assets.h>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace
{
    std::filesystem::path DatabaseTestRoot(const char* name = "artnae_asset_database_tests")
    {
        return std::filesystem::temp_directory_path() / name;
    }

    void ResetRoot(const std::filesystem::path& root)
    {
        std::error_code error;
        std::filesystem::remove_all(root, error);
        std::filesystem::create_directories(root, error);
    }

    void WriteText(const std::filesystem::path& path, std::string_view contents)
    {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    }

    std::string ReadText(const std::filesystem::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        std::string contents((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        return contents;
    }

    std::uint64_t FnvOf(std::string_view text)
    {
        return Artnae::HashBytes(std::as_bytes(std::span{text.data(), text.size()}));
    }

    Artnae::AssetRecord MakeRecord(
        const Artnae::AssetId& id,
        const char* relativePath,
        Artnae::AssetType type,
        std::uintmax_t size,
        std::uint64_t hash,
        std::int64_t marker)
    {
        return Artnae::AssetRecord{
            .Id = id,
            .RelativePath = std::filesystem::path{relativePath},
            .Type = type,
            .Size = size,
            .ContentHash = hash,
            .LastWriteMarker = marker,
            .Dependencies = {}
        };
    }
}

TEST_CASE("AssetId generates valid unique canonical UUIDs and parses strictly")
{
    Artnae::AssetId empty;
    REQUIRE_FALSE(empty.IsValid());
    REQUIRE(empty.ToString().empty());

    std::unordered_set<std::string> seen;
    for (int index = 0; index < 128; ++index)
    {
        const Artnae::AssetId id = Artnae::AssetId::Generate();
        REQUIRE(id.IsValid());
        const std::string text = id.ToString();
        REQUIRE(text.size() == 36);
        REQUIRE(text[8] == '-');
        REQUIRE(text[13] == '-');
        REQUIRE(text[18] == '-');
        REQUIRE(text[23] == '-');
        REQUIRE(seen.insert(text).second);

        const auto parsed = Artnae::AssetId::Parse(text);
        REQUIRE(parsed.has_value());
        REQUIRE(*parsed == id);
        REQUIRE(std::hash<Artnae::AssetId>{}(*parsed) ==
            std::hash<Artnae::AssetId>{}(id));

        std::string uppercase = text;
        for (char& character : uppercase)
        {
            if (character >= 'a' && character <= 'f')
                character = static_cast<char>(character - 'a' + 'A');
        }
        const auto parsedUppercase = Artnae::AssetId::Parse(uppercase);
        REQUIRE(parsedUppercase.has_value());
        REQUIRE(*parsedUppercase == id);
    }

    REQUIRE_FALSE(Artnae::AssetId::Parse("").has_value());
    REQUIRE_FALSE(Artnae::AssetId::Parse("00000000-0000-0000-0000-000000000000").has_value());
    REQUIRE_FALSE(Artnae::AssetId::Parse("00000000000000000000000000000000").has_value());
    REQUIRE_FALSE(Artnae::AssetId::Parse("7d3f").has_value());
    REQUIRE_FALSE(Artnae::AssetId::Parse("7d3f0000_0000-0000-0000-000000000000").has_value());
    REQUIRE_FALSE(Artnae::AssetId::Parse("7d3f0000-0000-0000-0000-00000000000g").has_value());
}

TEST_CASE("Content hashing matches FNV-1a vectors and hashes files")
{
    REQUIRE(Artnae::HashBytes({}) == Artnae::Fnv1aOffsetBasis);
    REQUIRE(FnvOf("a") == 0xaf63dc4c8601ec8cull);
    REQUIRE(FnvOf("foobar") == 0x85944171f73967e8ull);

    Artnae::ContentHasher hasher;
    hasher.Update(std::string_view{"foo"});
    hasher.Update(std::string_view{"bar"});
    REQUIRE(hasher.Value() == FnvOf("foobar"));

    REQUIRE(Artnae::FormatContentHash(0) == "0000000000000000");
    const auto roundTripHash = Artnae::ParseContentHash(Artnae::FormatContentHash(0x9f2c00112233aabbull));
    REQUIRE(roundTripHash.has_value());
    REQUIRE(*roundTripHash == 0x9f2c00112233aabbull);
    REQUIRE(Artnae::ParseContentHash(Artnae::FormatContentHash(Artnae::Fnv1aOffsetBasis)).has_value());
    REQUIRE(Artnae::ParseContentHash("9F2C00112233AABB").has_value());
    REQUIRE_FALSE(Artnae::ParseContentHash("").has_value());
    REQUIRE_FALSE(Artnae::ParseContentHash("1234").has_value());
    REQUIRE_FALSE(Artnae::ParseContentHash("9f2c00112233aabg").has_value());

    const auto root = DatabaseTestRoot("artnae_asset_hash_tests");
    ResetRoot(root);
    const auto file = root / "binary.dat";
    std::string binaryData{"hello\0world\n", 12};
    WriteText(file, binaryData);

    std::uint64_t fileHash = 0;
    std::string error;
    REQUIRE(Artnae::HashFile(file, fileHash, &error));
    REQUIRE(error.empty());
    REQUIRE(fileHash == FnvOf(binaryData));

    REQUIRE_FALSE(Artnae::HashFile(root / "missing.dat", fileHash, &error));
    REQUIRE_FALSE(error.empty());

    std::filesystem::remove_all(root);
}

TEST_CASE("AssetDatabase saves and loads records, dependencies, and paths with spaces")
{
    const auto root = DatabaseTestRoot();
    ResetRoot(root);

    const Artnae::AssetId textureId = Artnae::AssetId::Generate();
    const Artnae::AssetId shaderId = Artnae::AssetId::Generate();
    const Artnae::AssetId materialId = Artnae::AssetId::Generate();

    Artnae::AssetDatabase database;
    auto texture = MakeRecord(textureId, "textures/checker tile.PNG",
        Artnae::AssetType::Texture, 2048, 0x9f2c00112233aabbull, 123456789);
    auto shader = MakeRecord(shaderId, "shaders/mesh.frag",
        Artnae::AssetType::Shader, 512, 0x1122334455667788ull, -42);
    auto material = MakeRecord(materialId, "materials/paint with spaces.artmat",
        Artnae::AssetType::Material, 64, 0xabcdef0123456789ull, 9001);
    material.Dependencies = {shaderId, textureId};

    std::string error;
    // Deliberately add out of path order to verify deterministic save order.
    REQUIRE(database.AddRecord(material, &error));
    REQUIRE(database.AddRecord(texture, &error));
    REQUIRE(database.AddRecord(shader, &error));
    REQUIRE(database.GetRecordCount() == 3);

    const auto databasePath = root / ".artnae" / "assets.artdb";
    REQUIRE(database.Save(databasePath, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(std::filesystem::exists(root / ".artnae" / "assets.artdb.tmp"));
    REQUIRE_FALSE(std::filesystem::exists(root / ".artnae" / "assets.artdb.bak"));

    const std::string saved = ReadText(databasePath);
    REQUIRE(saved.rfind("artnae_assets 1\n", 0) == 0);
    REQUIRE(saved.find("asset " + materialId.ToString() + " material 64 abcdef0123456789 9001 materials/paint with spaces.artmat\n") !=
        std::string::npos);
    REQUIRE(saved.find("dep " + materialId.ToString() + " " + shaderId.ToString() + "\n") !=
        std::string::npos);
    REQUIRE(saved.find("dep " + materialId.ToString() + " " + textureId.ToString() + "\n") !=
        std::string::npos);

    // Saved records are sorted by relative path.
    REQUIRE(saved.find("materials/paint with spaces.artmat") < saved.find("shaders/mesh.frag"));
    REQUIRE(saved.find("shaders/mesh.frag") < saved.find("textures/checker tile.PNG"));

    Artnae::AssetDatabase loaded;
    REQUIRE(loaded.Load(databasePath, &error));
    REQUIRE(error.empty());
    REQUIRE(loaded.GetRecordCount() == 3);

    const Artnae::AssetRecord* loadedMaterial = loaded.Find(materialId);
    REQUIRE(loadedMaterial != nullptr);
    REQUIRE(loadedMaterial->RelativePath.generic_string() == "materials/paint with spaces.artmat");
    REQUIRE(loadedMaterial->Type == Artnae::AssetType::Material);
    REQUIRE(loadedMaterial->Size == 64);
    REQUIRE(loadedMaterial->ContentHash == 0xabcdef0123456789ull);
    REQUIRE(loadedMaterial->LastWriteMarker == 9001);
    REQUIRE(loadedMaterial->Dependencies == std::vector<Artnae::AssetId>{shaderId, textureId});

    const Artnae::AssetRecord* loadedShader = loaded.FindByPath("shaders/./mesh.frag");
    REQUIRE(loadedShader != nullptr);
    REQUIRE(loadedShader->Id == shaderId);
    REQUIRE(loadedShader->LastWriteMarker == -42);
    REQUIRE(loaded.FindByPath("../escape.png") == nullptr);
    REQUIRE(loaded.FindByPath("") == nullptr);
    REQUIRE(loaded.Find(Artnae::AssetId::Generate()) == nullptr);

    // Saving over an existing file keeps the previous valid contents in .bak.
    Artnae::AssetRecord* mutableTexture = loaded.Find(textureId);
    REQUIRE(mutableTexture != nullptr);
    mutableTexture->LastWriteMarker = 777;
    REQUIRE(loaded.Save(databasePath, &error));
    REQUIRE(error.empty());
    REQUIRE(std::filesystem::exists(root / ".artnae" / "assets.artdb.bak"));
    REQUIRE(ReadText(root / ".artnae" / "assets.artdb.bak") == saved);

    Artnae::AssetDatabase reloaded;
    REQUIRE(reloaded.Load(databasePath, &error));
    const Artnae::AssetRecord* reloadedTexture = reloaded.Find(textureId);
    REQUIRE(reloadedTexture != nullptr);
    REQUIRE(reloadedTexture->LastWriteMarker == 777);
    REQUIRE(reloadedTexture->Size == 2048);
    REQUIRE(reloadedTexture->ContentHash == 0x9f2c00112233aabbull);

    // Header-only databases are valid and empty.
    const auto emptyPath = root / "empty.artdb";
    WriteText(emptyPath, "artnae_assets 1\n");
    Artnae::AssetDatabase emptyDatabase;
    REQUIRE(emptyDatabase.AddRecord(shader, &error));
    REQUIRE(emptyDatabase.Load(emptyPath, &error));
    REQUIRE(error.empty());
    REQUIRE(emptyDatabase.GetRecordCount() == 0);

    // Saving creates missing parent directories.
    const auto nestedPath = root / "nested" / "deeper" / "assets.artdb";
    REQUIRE(reloaded.Save(nestedPath, &error));
    REQUIRE(std::filesystem::is_regular_file(nestedPath));

    std::filesystem::remove_all(root);
}

TEST_CASE("AssetDatabase rejects invalid records, dependency edits, and save paths")
{
    const auto root = DatabaseTestRoot();
    ResetRoot(root);

    Artnae::AssetDatabase database;
    const Artnae::AssetId firstId = Artnae::AssetId::Generate();
    const Artnae::AssetId secondId = Artnae::AssetId::Generate();
    const Artnae::AssetId thirdId = Artnae::AssetId::Generate();
    std::string error;

    REQUIRE_FALSE(database.AddRecord(MakeRecord(
        Artnae::AssetId{}, "textures/a.png", Artnae::AssetType::Texture, 1, 1, 1), &error));
    REQUIRE_FALSE(error.empty());

    const std::array<const char*, 7> invalidPaths{
        "",
        "/absolute/path.png",
        "../escape.png",
        "folder/../../escape.png",
        "folder/line\nbreak.png",
        "folder/carriage\rreturn.png",
        "."
    };
    for (const char* invalidPath : invalidPaths)
    {
        REQUIRE_FALSE(database.AddRecord(MakeRecord(
            Artnae::AssetId::Generate(), invalidPath, Artnae::AssetType::Texture, 1, 1, 1), &error));
        REQUIRE_FALSE(error.empty());
    }
    REQUIRE(database.GetRecordCount() == 0);

    Artnae::AssetRecord first = MakeRecord(firstId, "textures/first.png",
        Artnae::AssetType::Texture, 10, 11, 12);
    Artnae::AssetRecord second = MakeRecord(secondId, "textures/second.png",
        Artnae::AssetType::Texture, 20, 21, 22);
    Artnae::AssetRecord third = MakeRecord(thirdId, "materials/third.artmat",
        Artnae::AssetType::Material, 30, 31, 32);

    REQUIRE(database.AddRecord(first, &error));
    REQUIRE(database.AddRecord(second, &error));
    REQUIRE_FALSE(database.AddRecord(first, &error));
    REQUIRE_FALSE(error.empty());

    Artnae::AssetRecord duplicatePath = MakeRecord(
        Artnae::AssetId::Generate(), "textures/./first.png", Artnae::AssetType::Texture, 1, 1, 1);
    REQUIRE_FALSE(database.AddRecord(duplicatePath, &error));
    REQUIRE(error.empty() == false);

    Artnae::AssetRecord invalidDependency = MakeRecord(
        Artnae::AssetId::Generate(), "materials/bad-dep.artmat", Artnae::AssetType::Material, 1, 1, 1);
    invalidDependency.Dependencies = {Artnae::AssetId{}};
    REQUIRE_FALSE(database.AddRecord(invalidDependency, &error));
    invalidDependency.Id = Artnae::AssetId::Generate();
    invalidDependency.Dependencies = {invalidDependency.Id};
    REQUIRE_FALSE(database.AddRecord(invalidDependency, &error));
    const Artnae::AssetId duplicateDepId = Artnae::AssetId::Generate();
    invalidDependency.Dependencies = {duplicateDepId, duplicateDepId};
    REQUIRE_FALSE(database.AddRecord(invalidDependency, &error));
    REQUIRE(database.GetRecordCount() == 2);

    REQUIRE_FALSE(database.AddDependency(thirdId, firstId, &error));
    REQUIRE_FALSE(database.AddDependency(firstId, Artnae::AssetId{}, &error));
    REQUIRE_FALSE(database.AddDependency(firstId, firstId, &error));
    REQUIRE(database.AddDependency(firstId, secondId, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(database.AddDependency(firstId, secondId, &error));

    REQUIRE_FALSE(database.SetDependencies(firstId, {firstId}, &error));
    REQUIRE_FALSE(database.SetDependencies(firstId, {secondId, secondId}, &error));
    REQUIRE_FALSE(database.SetDependencies(thirdId, {firstId}, &error));
    REQUIRE(database.Find(firstId)->Dependencies == std::vector<Artnae::AssetId>{secondId});
    REQUIRE(database.SetDependencies(firstId, {thirdId}, &error));
    REQUIRE(database.Find(firstId)->Dependencies == std::vector<Artnae::AssetId>{thirdId});

    REQUIRE(database.AddRecord(third, &error));
    REQUIRE_FALSE(database.Save("", &error));
    REQUIRE_FALSE(error.empty());

    std::filesystem::remove_all(root);
}

TEST_CASE("AssetDatabase load failures preserve state and back up corrupt files")
{
    const auto root = DatabaseTestRoot();
    ResetRoot(root);

    const Artnae::AssetId existingId = Artnae::AssetId::Generate();
    Artnae::AssetDatabase database;
    std::string error;
    REQUIRE(database.AddRecord(MakeRecord(existingId, "textures/keep.png",
        Artnae::AssetType::Texture, 5, 6, 7), &error));

    // Missing file.
    const auto missingPath = root / "missing.artdb";
    REQUIRE_FALSE(database.Load(missingPath, &error));
    REQUIRE(error.find("could not be opened") != std::string::npos);
    REQUIRE_FALSE(std::filesystem::exists(root / "missing.artdb.corrupt"));
    REQUIRE(database.GetRecordCount() == 1);
    REQUIRE(database.Find(existingId) != nullptr);

    // Unsupported version is rejected without treating the file as corrupt.
    const auto unsupportedPath = root / "unsupported.artdb";
    WriteText(unsupportedPath, "artnae_assets 2\n");
    REQUIRE_FALSE(database.Load(unsupportedPath, &error));
    REQUIRE(error.find("Unsupported asset database format version") != std::string::npos);
    REQUIRE(error.find("2") != std::string::npos);
    REQUIRE_FALSE(std::filesystem::exists(root / "unsupported.artdb.corrupt"));
    REQUIRE(ReadText(unsupportedPath) == "artnae_assets 2\n");
    REQUIRE(database.GetRecordCount() == 1);

    const std::string validId = Artnae::AssetId::Generate().ToString();
    const std::string otherId = Artnae::AssetId::Generate().ToString();
    const std::vector<std::string> malformedFiles{
        "",
        "not_an_asset_database\n",
        "artnae_assets 1\n\n",
        "artnae_assets 1\nblob record\n",
        "artnae_assets 1\nasset " + validId + " texture 1\n",
        "artnae_assets 1\nasset not-a-guid texture 1 0000000000000000 0 a.png\n",
        "artnae_assets 1\nasset " + validId + " bogus 1 0000000000000000 0 a.png\n",
        "artnae_assets 1\nasset " + validId + " texture size 0000000000000000 0 a.png\n",
        "artnae_assets 1\nasset " + validId + " texture 1 short 0 a.png\n",
        "artnae_assets 1\nasset " + validId + " texture 1 0000000000000000 marker a.png\n",
        "artnae_assets 1\nasset " + validId + " texture 1 0000000000000000 0\n",
        "artnae_assets 1\nasset " + validId + " texture 1 0000000000000000 0 ../escape.png\n",
        "artnae_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "asset " + validId + " texture 2 0000000000000000 0 b\n",
        "artnae_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "asset " + otherId + " texture 2 0000000000000000 0 a\n",
        "artnae_assets 1\ndep " + validId + " " + otherId + "\n",
        "artnae_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "dep " + validId + " not-a-guid\n",
        "artnae_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "dep " + validId + " " + validId + "\n",
        "artnae_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "dep " + validId + " " + otherId + "\n"
            "dep " + validId + " " + otherId + "\n",
        "artnae_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "dep " + validId + " " + otherId + " extra\n"
    };

    std::size_t caseIndex = 0;
    for (const std::string& malformed : malformedFiles)
    {
        const auto corruptPath = root / ("corrupt_" + std::to_string(caseIndex) + ".artdb");
        WriteText(corruptPath, malformed);
        error.clear();
        REQUIRE_FALSE(database.Load(corruptPath, &error));
        REQUIRE_FALSE(error.empty());
        REQUIRE(error.find("Backed up corrupt database") != std::string::npos);
        REQUIRE(database.GetRecordCount() == 1);
        REQUIRE(database.Find(existingId) != nullptr);

        std::filesystem::path backupPath = corruptPath;
        backupPath += ".corrupt";
        REQUIRE(std::filesystem::is_regular_file(backupPath));
        REQUIRE(ReadText(backupPath) == malformed);
        REQUIRE(ReadText(corruptPath) == malformed);
        ++caseIndex;
    }

    // A second corrupt load with an existing .corrupt backup creates a unique backup name.
    const auto repeatedPath = root / "corrupt_0.artdb";
    const std::string oldBackup = ReadText(root / "corrupt_0.artdb.corrupt");
    WriteText(repeatedPath, "artnae_assets 1\nstill bad\n");
    REQUIRE_FALSE(database.Load(repeatedPath, &error));
    REQUIRE(error.find("corrupt_0.artdb.corrupt.1") != std::string::npos);
    REQUIRE(ReadText(root / "corrupt_0.artdb.corrupt") == oldBackup);
    REQUIRE(ReadText(root / "corrupt_0.artdb.corrupt.1") == "artnae_assets 1\nstill bad\n");

    std::filesystem::remove_all(root);
}
