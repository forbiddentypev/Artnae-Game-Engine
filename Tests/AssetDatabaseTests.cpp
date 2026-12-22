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
    std::filesystem::path DatabaseTestRoot(const char* name = "mofai_asset_database_tests")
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
        return Mofai::HashBytes(std::as_bytes(std::span{text.data(), text.size()}));
    }

    Mofai::AssetRecord MakeRecord(
        const Mofai::AssetId& id,
        const char* relativePath,
        Mofai::AssetType type,
        std::uintmax_t size,
        std::uint64_t hash,
        std::int64_t marker)
    {
        return Mofai::AssetRecord{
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
    Mofai::AssetId empty;
    REQUIRE_FALSE(empty.IsValid());
    REQUIRE(empty.ToString().empty());

    std::unordered_set<std::string> seen;
    for (int index = 0; index < 128; ++index)
    {
        const Mofai::AssetId id = Mofai::AssetId::Generate();
        REQUIRE(id.IsValid());
        const std::string text = id.ToString();
        REQUIRE(text.size() == 36);
        REQUIRE(text[8] == '-');
        REQUIRE(text[13] == '-');
        REQUIRE(text[18] == '-');
        REQUIRE(text[23] == '-');
        REQUIRE(seen.insert(text).second);

        const auto parsed = Mofai::AssetId::Parse(text);
        REQUIRE(parsed.has_value());
        REQUIRE(*parsed == id);
        REQUIRE(std::hash<Mofai::AssetId>{}(*parsed) ==
            std::hash<Mofai::AssetId>{}(id));

        std::string uppercase = text;
        for (char& character : uppercase)
        {
            if (character >= 'a' && character <= 'f')
                character = static_cast<char>(character - 'a' + 'A');
        }
        const auto parsedUppercase = Mofai::AssetId::Parse(uppercase);
        REQUIRE(parsedUppercase.has_value());
        REQUIRE(*parsedUppercase == id);
    }

    REQUIRE_FALSE(Mofai::AssetId::Parse("").has_value());
    REQUIRE_FALSE(Mofai::AssetId::Parse("00000000-0000-0000-0000-000000000000").has_value());
    REQUIRE_FALSE(Mofai::AssetId::Parse("00000000000000000000000000000000").has_value());
    REQUIRE_FALSE(Mofai::AssetId::Parse("7d3f").has_value());
    REQUIRE_FALSE(Mofai::AssetId::Parse("7d3f0000_0000-0000-0000-000000000000").has_value());
    REQUIRE_FALSE(Mofai::AssetId::Parse("7d3f0000-0000-0000-0000-00000000000g").has_value());
}

TEST_CASE("Content hashing matches FNV-1a vectors and hashes files")
{
    REQUIRE(Mofai::HashBytes({}) == Mofai::Fnv1aOffsetBasis);
    REQUIRE(FnvOf("a") == 0xaf63dc4c8601ec8cull);
    REQUIRE(FnvOf("foobar") == 0x85944171f73967e8ull);

    Mofai::ContentHasher hasher;
    hasher.Update(std::string_view{"foo"});
    hasher.Update(std::string_view{"bar"});
    REQUIRE(hasher.Value() == FnvOf("foobar"));

    REQUIRE(Mofai::FormatContentHash(0) == "0000000000000000");
    const auto roundTripHash = Mofai::ParseContentHash(Mofai::FormatContentHash(0x9f2c00112233aabbull));
    REQUIRE(roundTripHash.has_value());
    REQUIRE(*roundTripHash == 0x9f2c00112233aabbull);
    REQUIRE(Mofai::ParseContentHash(Mofai::FormatContentHash(Mofai::Fnv1aOffsetBasis)).has_value());
    REQUIRE(Mofai::ParseContentHash("9F2C00112233AABB").has_value());
    REQUIRE_FALSE(Mofai::ParseContentHash("").has_value());
    REQUIRE_FALSE(Mofai::ParseContentHash("1234").has_value());
    REQUIRE_FALSE(Mofai::ParseContentHash("9f2c00112233aabg").has_value());

    const auto root = DatabaseTestRoot("mofai_asset_hash_tests");
    ResetRoot(root);
    const auto file = root / "binary.dat";
    std::string binaryData{"hello\0world\n", 12};
    WriteText(file, binaryData);

    std::uint64_t fileHash = 0;
    std::string error;
    REQUIRE(Mofai::HashFile(file, fileHash, &error));
    REQUIRE(error.empty());
    REQUIRE(fileHash == FnvOf(binaryData));

    REQUIRE_FALSE(Mofai::HashFile(root / "missing.dat", fileHash, &error));
    REQUIRE_FALSE(error.empty());

    std::filesystem::remove_all(root);
}

TEST_CASE("AssetDatabase saves and loads records, dependencies, and paths with spaces")
{
    const auto root = DatabaseTestRoot();
    ResetRoot(root);

    const Mofai::AssetId textureId = Mofai::AssetId::Generate();
    const Mofai::AssetId shaderId = Mofai::AssetId::Generate();
    const Mofai::AssetId materialId = Mofai::AssetId::Generate();

    Mofai::AssetDatabase database;
    auto texture = MakeRecord(textureId, "textures/checker tile.PNG",
        Mofai::AssetType::Texture, 2048, 0x9f2c00112233aabbull, 123456789);
    auto shader = MakeRecord(shaderId, "shaders/mesh.frag",
        Mofai::AssetType::Shader, 512, 0x1122334455667788ull, -42);
    auto material = MakeRecord(materialId, "materials/paint with spaces.artmat",
        Mofai::AssetType::Material, 64, 0xabcdef0123456789ull, 9001);
    material.Dependencies = {shaderId, textureId};

    std::string error;
    // Deliberately add out of path order to verify deterministic save order.
    REQUIRE(database.AddRecord(material, &error));
    REQUIRE(database.AddRecord(texture, &error));
    REQUIRE(database.AddRecord(shader, &error));
    REQUIRE(database.GetRecordCount() == 3);

    const auto databasePath = root / ".mofai" / "assets.artdb";
    REQUIRE(database.Save(databasePath, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(std::filesystem::exists(root / ".mofai" / "assets.artdb.tmp"));
    REQUIRE_FALSE(std::filesystem::exists(root / ".mofai" / "assets.artdb.bak"));

    const std::string saved = ReadText(databasePath);
    REQUIRE(saved.rfind("mofai_assets 1\n", 0) == 0);
    REQUIRE(saved.find("asset " + materialId.ToString() + " material 64 abcdef0123456789 9001 materials/paint with spaces.artmat\n") !=
        std::string::npos);
    REQUIRE(saved.find("dep " + materialId.ToString() + " " + shaderId.ToString() + "\n") !=
        std::string::npos);
    REQUIRE(saved.find("dep " + materialId.ToString() + " " + textureId.ToString() + "\n") !=
        std::string::npos);

    // Saved records are sorted by relative path.
    REQUIRE(saved.find("materials/paint with spaces.artmat") < saved.find("shaders/mesh.frag"));
    REQUIRE(saved.find("shaders/mesh.frag") < saved.find("textures/checker tile.PNG"));

    Mofai::AssetDatabase loaded;
    REQUIRE(loaded.Load(databasePath, &error));
    REQUIRE(error.empty());
    REQUIRE(loaded.GetRecordCount() == 3);

    const Mofai::AssetRecord* loadedMaterial = loaded.Find(materialId);
    REQUIRE(loadedMaterial != nullptr);
    REQUIRE(loadedMaterial->RelativePath.generic_string() == "materials/paint with spaces.artmat");
    REQUIRE(loadedMaterial->Type == Mofai::AssetType::Material);
    REQUIRE(loadedMaterial->Size == 64);
    REQUIRE(loadedMaterial->ContentHash == 0xabcdef0123456789ull);
    REQUIRE(loadedMaterial->LastWriteMarker == 9001);
    REQUIRE(loadedMaterial->Dependencies == std::vector<Mofai::AssetId>{shaderId, textureId});

    const Mofai::AssetRecord* loadedShader = loaded.FindByPath("shaders/./mesh.frag");
    REQUIRE(loadedShader != nullptr);
    REQUIRE(loadedShader->Id == shaderId);
    REQUIRE(loadedShader->LastWriteMarker == -42);
    REQUIRE(loaded.FindByPath("../escape.png") == nullptr);
    REQUIRE(loaded.FindByPath("") == nullptr);
    REQUIRE(loaded.Find(Mofai::AssetId::Generate()) == nullptr);

    // Saving over an existing file keeps the previous valid contents in .bak.
    Mofai::AssetRecord* mutableTexture = loaded.Find(textureId);
    REQUIRE(mutableTexture != nullptr);
    mutableTexture->LastWriteMarker = 777;
    REQUIRE(loaded.Save(databasePath, &error));
    REQUIRE(error.empty());
    REQUIRE(std::filesystem::exists(root / ".mofai" / "assets.artdb.bak"));
    REQUIRE(ReadText(root / ".mofai" / "assets.artdb.bak") == saved);

    Mofai::AssetDatabase reloaded;
    REQUIRE(reloaded.Load(databasePath, &error));
    const Mofai::AssetRecord* reloadedTexture = reloaded.Find(textureId);
    REQUIRE(reloadedTexture != nullptr);
    REQUIRE(reloadedTexture->LastWriteMarker == 777);
    REQUIRE(reloadedTexture->Size == 2048);
    REQUIRE(reloadedTexture->ContentHash == 0x9f2c00112233aabbull);

    // Header-only databases are valid and empty.
    const auto emptyPath = root / "empty.artdb";
    WriteText(emptyPath, "mofai_assets 1\n");
    Mofai::AssetDatabase emptyDatabase;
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

    Mofai::AssetDatabase database;
    const Mofai::AssetId firstId = Mofai::AssetId::Generate();
    const Mofai::AssetId secondId = Mofai::AssetId::Generate();
    const Mofai::AssetId thirdId = Mofai::AssetId::Generate();
    std::string error;

    REQUIRE_FALSE(database.AddRecord(MakeRecord(
        Mofai::AssetId{}, "textures/a.png", Mofai::AssetType::Texture, 1, 1, 1), &error));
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
            Mofai::AssetId::Generate(), invalidPath, Mofai::AssetType::Texture, 1, 1, 1), &error));
        REQUIRE_FALSE(error.empty());
    }
    REQUIRE(database.GetRecordCount() == 0);

    Mofai::AssetRecord first = MakeRecord(firstId, "textures/first.png",
        Mofai::AssetType::Texture, 10, 11, 12);
    Mofai::AssetRecord second = MakeRecord(secondId, "textures/second.png",
        Mofai::AssetType::Texture, 20, 21, 22);
    Mofai::AssetRecord third = MakeRecord(thirdId, "materials/third.artmat",
        Mofai::AssetType::Material, 30, 31, 32);

    REQUIRE(database.AddRecord(first, &error));
    REQUIRE(database.AddRecord(second, &error));
    REQUIRE_FALSE(database.AddRecord(first, &error));
    REQUIRE_FALSE(error.empty());

    Mofai::AssetRecord duplicatePath = MakeRecord(
        Mofai::AssetId::Generate(), "textures/./first.png", Mofai::AssetType::Texture, 1, 1, 1);
    REQUIRE_FALSE(database.AddRecord(duplicatePath, &error));
    REQUIRE(error.empty() == false);

    Mofai::AssetRecord invalidDependency = MakeRecord(
        Mofai::AssetId::Generate(), "materials/bad-dep.artmat", Mofai::AssetType::Material, 1, 1, 1);
    invalidDependency.Dependencies = {Mofai::AssetId{}};
    REQUIRE_FALSE(database.AddRecord(invalidDependency, &error));
    invalidDependency.Id = Mofai::AssetId::Generate();
    invalidDependency.Dependencies = {invalidDependency.Id};
    REQUIRE_FALSE(database.AddRecord(invalidDependency, &error));
    const Mofai::AssetId duplicateDepId = Mofai::AssetId::Generate();
    invalidDependency.Dependencies = {duplicateDepId, duplicateDepId};
    REQUIRE_FALSE(database.AddRecord(invalidDependency, &error));
    REQUIRE(database.GetRecordCount() == 2);

    REQUIRE_FALSE(database.AddDependency(thirdId, firstId, &error));
    REQUIRE_FALSE(database.AddDependency(firstId, Mofai::AssetId{}, &error));
    REQUIRE_FALSE(database.AddDependency(firstId, firstId, &error));
    REQUIRE(database.AddDependency(firstId, secondId, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(database.AddDependency(firstId, secondId, &error));

    REQUIRE_FALSE(database.SetDependencies(firstId, {firstId}, &error));
    REQUIRE_FALSE(database.SetDependencies(firstId, {secondId, secondId}, &error));
    REQUIRE_FALSE(database.SetDependencies(thirdId, {firstId}, &error));
    REQUIRE(database.Find(firstId)->Dependencies == std::vector<Mofai::AssetId>{secondId});
    REQUIRE(database.SetDependencies(firstId, {thirdId}, &error));
    REQUIRE(database.Find(firstId)->Dependencies == std::vector<Mofai::AssetId>{thirdId});

    REQUIRE(database.AddRecord(third, &error));
    REQUIRE_FALSE(database.Save("", &error));
    REQUIRE_FALSE(error.empty());

    std::filesystem::remove_all(root);
}

TEST_CASE("AssetDatabase load failures preserve state and back up corrupt files")
{
    const auto root = DatabaseTestRoot();
    ResetRoot(root);

    const Mofai::AssetId existingId = Mofai::AssetId::Generate();
    Mofai::AssetDatabase database;
    std::string error;
    REQUIRE(database.AddRecord(MakeRecord(existingId, "textures/keep.png",
        Mofai::AssetType::Texture, 5, 6, 7), &error));

    // Missing file.
    const auto missingPath = root / "missing.artdb";
    REQUIRE_FALSE(database.Load(missingPath, &error));
    REQUIRE(error.find("could not be opened") != std::string::npos);
    REQUIRE_FALSE(std::filesystem::exists(root / "missing.artdb.corrupt"));
    REQUIRE(database.GetRecordCount() == 1);
    REQUIRE(database.Find(existingId) != nullptr);

    // Unsupported version is rejected without treating the file as corrupt.
    const auto unsupportedPath = root / "unsupported.artdb";
    WriteText(unsupportedPath, "mofai_assets 2\n");
    REQUIRE_FALSE(database.Load(unsupportedPath, &error));
    REQUIRE(error.find("Unsupported asset database format version") != std::string::npos);
    REQUIRE(error.find("2") != std::string::npos);
    REQUIRE_FALSE(std::filesystem::exists(root / "unsupported.artdb.corrupt"));
    REQUIRE(ReadText(unsupportedPath) == "mofai_assets 2\n");
    REQUIRE(database.GetRecordCount() == 1);

    const std::string validId = Mofai::AssetId::Generate().ToString();
    const std::string otherId = Mofai::AssetId::Generate().ToString();
    const std::vector<std::string> malformedFiles{
        "",
        "not_an_asset_database\n",
        "mofai_assets 1\n\n",
        "mofai_assets 1\nblob record\n",
        "mofai_assets 1\nasset " + validId + " texture 1\n",
        "mofai_assets 1\nasset not-a-guid texture 1 0000000000000000 0 a.png\n",
        "mofai_assets 1\nasset " + validId + " bogus 1 0000000000000000 0 a.png\n",
        "mofai_assets 1\nasset " + validId + " texture size 0000000000000000 0 a.png\n",
        "mofai_assets 1\nasset " + validId + " texture 1 short 0 a.png\n",
        "mofai_assets 1\nasset " + validId + " texture 1 0000000000000000 marker a.png\n",
        "mofai_assets 1\nasset " + validId + " texture 1 0000000000000000 0\n",
        "mofai_assets 1\nasset " + validId + " texture 1 0000000000000000 0 ../escape.png\n",
        "mofai_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "asset " + validId + " texture 2 0000000000000000 0 b\n",
        "mofai_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "asset " + otherId + " texture 2 0000000000000000 0 a\n",
        "mofai_assets 1\ndep " + validId + " " + otherId + "\n",
        "mofai_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "dep " + validId + " not-a-guid\n",
        "mofai_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "dep " + validId + " " + validId + "\n",
        "mofai_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
            "dep " + validId + " " + otherId + "\n"
            "dep " + validId + " " + otherId + "\n",
        "mofai_assets 1\nasset " + validId + " texture 1 0000000000000000 0 a\n"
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
    WriteText(repeatedPath, "mofai_assets 1\nstill bad\n");
    REQUIRE_FALSE(database.Load(repeatedPath, &error));
    REQUIRE(error.find("corrupt_0.artdb.corrupt.1") != std::string::npos);
    REQUIRE(ReadText(root / "corrupt_0.artdb.corrupt") == oldBackup);
    REQUIRE(ReadText(root / "corrupt_0.artdb.corrupt.1") == "mofai_assets 1\nstill bad\n");

    std::filesystem::remove_all(root);
}

TEST_CASE("AssetDatabase reads legacy Artnae headers and saves new databases with Mofai identity")
{
    const auto root = DatabaseTestRoot("legacy_header");
    ResetRoot(root);

    const Mofai::AssetId textureId = Mofai::AssetId::Generate();
    const auto legacyPath = root / ".artnae" / "assets.artdb";
    {
        Mofai::AssetDatabase seeded;
        std::string error;
        REQUIRE(seeded.AddRecord(MakeRecord(textureId, "textures/legacy.png",
            Mofai::AssetType::Texture, 12, 0x0102030405060708ull, 42), &error));
        REQUIRE(seeded.Save(legacyPath, &error));
        const std::string saved = ReadText(legacyPath);
        REQUIRE(saved.starts_with("mofai_assets 1\n"));
        WriteText(legacyPath, "artnae_assets 1\n" + saved.substr(std::string{"mofai_assets 1\n"}.size()));
    }
    const std::string legacyContents = ReadText(legacyPath);

    Mofai::AssetDatabase loaded;
    std::string error;
    REQUIRE(loaded.Load(legacyPath, &error));
    REQUIRE(error.empty());
    const Mofai::AssetRecord* record = loaded.Find(textureId);
    REQUIRE(record != nullptr);
    REQUIRE(record->RelativePath.generic_string() == "textures/legacy.png");
    REQUIRE(record->ContentHash == 0x0102030405060708ull);
    REQUIRE(ReadText(legacyPath) == legacyContents);

    const auto newPath = root / ".mofai" / "assets.artdb";
    REQUIRE(loaded.Save(newPath, &error));
    REQUIRE(error.empty());
    REQUIRE(ReadText(newPath).starts_with("mofai_assets 1\n"));

    WriteText(legacyPath, "artnae_assets 2\n");
    Mofai::AssetDatabase rejected;
    REQUIRE_FALSE(rejected.Load(legacyPath, &error));
    REQUIRE(error.find("Unsupported asset database format version") != std::string::npos);
    REQUIRE_FALSE(std::filesystem::exists(root / ".artnae" / "assets.artdb.corrupt"));
    REQUIRE(ReadText(legacyPath) == "artnae_assets 2\n");

    std::filesystem::remove_all(root);
}
