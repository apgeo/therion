#include "thtmpdir.h"
#include "thinit.h"
#include "therion.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {

// Sets tmp-path (and a command name for warnings) for one test and restores them afterwards.
struct tmp_path_setter {
    std::string prev;
    char * prev_cmd;
    explicit tmp_path_setter(const fs::path& p) : prev(thini.tmp_path), prev_cmd(thexecute_cmd) {
        static char cmd[] = "utest";
        if (thexecute_cmd == nullptr)
            thexecute_cmd = cmd;  // used in warning messages
        thini.tmp_path = p.string();
    }
    ~tmp_path_setter() {
        thini.tmp_path = prev;
        thexecute_cmd = prev_cmd;
    }
    tmp_path_setter(const tmp_path_setter&) = delete;
    tmp_path_setter& operator=(const tmp_path_setter&) = delete;
};

// Scratch directory inside the current (build) directory, removed after the test.
struct scratch_dir {
    fs::path path;
    explicit scratch_dir(const char* name) : path(fs::absolute(name)) {
        fs::remove_all(path);
        fs::create_directory(path);
    }
    ~scratch_dir() { fs::remove_all(path); }
    scratch_dir(const scratch_dir&) = delete;
    scratch_dir& operator=(const scratch_dir&) = delete;
};

}

TEST_CASE("thtmpdir does not delete an existing tmp-path directory")
{
    const scratch_dir scratch("utest-thtmpdir-existing");
    const auto dir = scratch.path / "tmp";
    fs::create_directory(dir);
    std::ofstream(dir / "keep.txt") << "keep\n";

    const tmp_path_setter setter(dir);
    {
        thtmpdir tmp;
        tmp.delete_on();
        std::ofstream(tmp.get_file_name("data.tmp")) << "temporary\n";
        tmp.remove();
    }

    CHECK(fs::is_directory(dir));
    CHECK(fs::exists(dir / "keep.txt"));
}

TEST_CASE("thtmpdir removes a tmp-path directory it created")
{
    const scratch_dir scratch("utest-thtmpdir-created");
    const auto dir = scratch.path / "tmp";

    const tmp_path_setter setter(dir);
    {
        thtmpdir tmp;
        tmp.delete_on();
        REQUIRE(fs::path(tmp.get_dir_name()) == dir);
        REQUIRE(fs::is_directory(dir));
        std::ofstream(tmp.get_file_name("data.tmp")) << "temporary\n";
        tmp.remove();
    }

    CHECK_FALSE(fs::exists(dir));
    CHECK(fs::is_directory(scratch.path));
}
