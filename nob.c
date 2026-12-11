// This is your build script. You only need to "bootstrap" it once with `cc -o
// nob nob.c` (you can call the executable whatever actually) or `cl nob.c` on
// MSVC. After that every time you run the `nob` executable if it detects that
// you modifed nob.c it will rebuild itself automatically thanks to
// NOB_GO_REBUILD_URSELF (see below)

// nob.h is an stb-style library
// https://github.com/nothings/stb/blob/master/docs/stb_howto.txt What that
// means is that it's a single file that acts both like .c and .h files, but by
// default when you include it, it acts only as .h. To make it include
// implementations of the functions you must define NOB_IMPLEMENTATION macro.
// This is done to give you full control over where the implementations go.
#define NOB_IMPLEMENTATION

// Always keep a copy of nob.h in your repo. One of my main pet peeves with
// build systems like CMake and Autotools is that the codebases that use them
// naturally rot. That is if you do not actively update your build scripts, they
// may not work with the latest version of the build tools. Here we basically
// include the entirety of the source code of the tool along with the code base.
// It will never get outdated (unless you got no standard compliant C compiler
// lying around, but at that point why are you trying to build a C project?)
//
// (In these examples we actually symlinking nob.h, but this is to keep nob.h-s
// synced among all the examples)
#include "./include/nob.h"

// Some folder paths that we use throughout the build process.
#define BUILD_FOLDER "build/"
#define SRC_FOLDER "src/"

int main(int argc, char **argv) {
  // This line enables the self-rebuilding. It detects when nob.c is updated and
  // auto rebuilds it then runs it again.
  NOB_GO_REBUILD_URSELF(argc, argv);

  if (!nob_mkdir_if_not_exists(BUILD_FOLDER))
    return 1;

  char *input_paths[2] = {0};
  input_paths[0] = SRC_FOLDER "main.c";
  input_paths[1] = SRC_FOLDER "viewer.c";

  char *binary_path = BUILD_FOLDER "pdfviewer";

  Nob_File_Paths source_paths = {0};
  nob_da_append_many(&source_paths, input_paths, 2);

  Nob_Cmd cmd = {0};
  Nob_Cmd run_cmd = {0};

  nob_cmd_append(&cmd, "cc", "-g", "-O0", "-fsanitize=address,undefined",
                 "-Wall", "-Wextra", "-lraylib", "-lmupdf", "-Iinclude", "-lm",
                 "-o", binary_path, source_paths.items[0],
                 SRC_FOLDER "fuzzy_match.c", source_paths.items[1]);

  int rebuild_is_needed =
      nob_needs_rebuild(binary_path, source_paths.items, source_paths.count);
  if (rebuild_is_needed < 0)
    exit(1);
  if (rebuild_is_needed) {
    if (!nob_cmd_run(&cmd))
      return 1;
  }
  NOB_FREE(source_paths.items);

  nob_cmd_append(&run_cmd, "./build/pdfviewer", argv[1]);
  if (!nob_cmd_run(&run_cmd))
    return 1;

  return 0;
}
