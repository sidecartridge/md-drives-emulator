#include "workdir_tests.h"

#include "test_runner.h"

static void cleanup_relative_file_ops_folder(void) {
  Dsetpath("\\");
  Fdelete("RELPATH\\RELFILE.TXT");
  Fdelete("RELPATH\\RELNEW.TXT");
  Ddelete("RELPATH");
}

void test_change_directory_and_getpath() {
  Dcreate("CHDIR");
  int set_result = Dsetpath("CHDIR");
  assert_result("Change directory to CHDIR", set_result, 0);

  char buffer[64] = {0};
  int get_result = Dgetpath(buffer, 0);
  assert_result("Get current directory on drive 0", get_result, 0);
  assert_result("Verify current directory is CHDIR", strcmp(buffer, "\\CHDIR"),
                0);

  Dsetpath("..\\");  // Return to parent
  Ddelete("CHDIR");
}

void test_change_to_nonexistent_directory() {
  int result = Dsetpath("NOEXIST");
  assert_result("Attempt to change to nonexistent directory", result,
                -34);  // EACCDN
}

void test_return_to_parent_directory() {
  Dsetpath("\\");  // Start the test from root
  Dcreate("LEVEL1");
  Dsetpath("LEVEL1");
  Dcreate("LEVEL2");
  Dsetpath("LEVEL2");

  int result = Dsetpath("..\\");
  assert_result("Return to LEVEL1 using ..", result, 0);

  result = Dsetpath("..\\");
  assert_result("Return to root from LEVEL1", result, 0);

  Dsetpath(".\\");  // Just in case
  Ddelete("LEVEL1\\LEVEL2");
  Ddelete("LEVEL1");
}

void test_query_free_space_on_drive_C() {
  Dfree free_info;
  int result = Dfree(&free_info, 3);  // Drive C
  assert_result("Query free space on default drive", result, 0);
  assert_result("Verify total clusters > 0", (free_info.b_total != 0), TRUE);
  assert_result("Verify free clusters > 0", (free_info.b_free > 0), TRUE);
}

void test_query_free_space_on_default_drive() {
  Dfree free_info;
  int result = Dfree(&free_info, 0);  // Default drive
  assert_result("Query free space on default drive", result, 0);
  assert_result("Verify total clusters > 0", (free_info.b_total != 0), TRUE);
  assert_result("Verify free clusters > 0", (free_info.b_free > 0), TRUE);
}

void test_get_and_set_drive() {
  int current_drive = Dgetdrv();
  assert_result("Get current drive",
                (current_drive >= 0 && current_drive <= 15), 1);

  int result = Dsetdrv(current_drive);
  assert_result("Set drive to current drive again (should succeed)",
                (result & (1 << current_drive)) ? TRUE : FALSE, TRUE);
}

void test_relative_file_operations_in_current_directory() {
  char buffer[16] = {0};
  int handle = 0;
  long read = 0;

  cleanup_relative_file_ops_folder();

  assert_result("Create folder RELPATH", Dcreate("RELPATH"), 0);
  assert_result("Change directory to RELPATH", Dsetpath("RELPATH"), 0);

  handle = Fcreate("RELFILE.TXT", 0);
  assert_result("Create RELFILE.TXT using relative path", handle >= 0, TRUE);
  if (handle >= 0) {
    assert_result("Write RELFILE.TXT using relative path",
                  Fwrite(handle, 5, "HELLO"), 5);
    assert_result("Close RELFILE.TXT after create", Fclose(handle), 0);
  }

  handle = Fopen("RELFILE.TXT", 0);
  assert_result("Open RELFILE.TXT using relative path", handle >= 0, TRUE);
  if (handle >= 0) {
    read = Fread(handle, 5, buffer);
    assert_result("Read RELFILE.TXT using relative path", read, 5);
    assert_result("RELFILE.TXT content matches", strcmp(buffer, "HELLO"), 0);
    assert_result("Close RELFILE.TXT after read", Fclose(handle), 0);
  }

  assert_result("Rename RELFILE.TXT to RELNEW.TXT using relative paths",
                Frename(0, "RELFILE.TXT", "RELNEW.TXT"), 0);

  handle = Fopen("RELFILE.TXT", 0);
  assert_result("Old relative filename no longer opens", handle, -33);

  memset(buffer, 0, sizeof(buffer));
  handle = Fopen("RELNEW.TXT", 0);
  assert_result("Open RELNEW.TXT using relative path", handle >= 0, TRUE);
  if (handle >= 0) {
    read = Fread(handle, 5, buffer);
    assert_result("Read RELNEW.TXT using relative path", read, 5);
    assert_result("RELNEW.TXT content matches", strcmp(buffer, "HELLO"), 0);
    assert_result("Close RELNEW.TXT after read", Fclose(handle), 0);
  }

  assert_result("Delete RELNEW.TXT using relative path", Fdelete("RELNEW.TXT"),
                0);
  assert_result("Return to root after relative file operations", Dsetpath("..\\"),
                0);
  assert_result("Delete folder RELPATH after relative file operations",
                Ddelete("RELPATH"), 0);

  cleanup_relative_file_ops_folder();
}

// Listing a folder on the GEMDRIVE drive must leave the caller's current drive
// alone: the desktop does not expect opening a window to change it.
void test_search_keeps_the_current_drive(void) {
  int gem_drive = Dgetdrv();
  char pattern[16];
  sprintf(pattern, "%c:\\*.*", 'A' + gem_drive);

  // A DTA of our own: the process one may still point wherever an earlier
  // test left it.
  static char own_dta[44];
  void *old_dta = (void *)Fgetdta();
  Fsetdta(own_dta);

  Dsetdrv(0); /* A: */
  int first = Fsfirst(pattern, 0x10);
  int after_first = Dgetdrv();
  int next = (first == 0) ? Fsnext() : -1;
  int after_next = Dgetdrv();
  Dsetdrv(gem_drive);
  Fsetdta(old_dta);

  assert_result("Fsfirst on the GEMDRIVE drive found something", first, 0);
  assert_result("Fsfirst left the current drive alone", after_first, 0);
  if (next == 0) {
    assert_result("Fsnext left the current drive alone", after_next, 0);
  }
}

// Dgetpath(buffer, 0) asks for the current drive's path, which is not the
// GEMDRIVE drive's when another drive is current. The other drive here is one
// that is not on the machine, so no disk is touched: GEMDOS answers EDRIVE
// (-46) on TOS 1.04 to 2.06 and EmuTOS, EPTHNF (-34) on TOS 4.04.
void test_getpath_of_another_current_drive(void) {
  int gem_drive = Dgetdrv();
  long map = Drvmap();
  int absent = -1;
  for (int d = 15; d >= 3 && absent < 0; d--)
    if (!(map & (1L << d))) absent = d;
  assert_result("A drive letter that is not on this machine", absent > 0,
                TRUE);
  if (absent < 0) return;

  char path[80] = "UNTOUCHED";
  Dsetdrv(absent);
  int result = Dgetpath(path, 0);
  int after = Dgetdrv();
  Dsetdrv(gem_drive);
  print("Dgetpath(0) with %c: current: %d \"%s\"\r\n", 'A' + absent, result,
        path);

  assert_result("Dgetpath(0) with a missing drive current", result,
                tos_version() >= 0x0400 ? -34 : -46);
  assert_result("Dgetpath(0) left the current drive alone", after, absent);

  result = Dgetpath(path, 0);
  assert_result("Dgetpath(0) with this drive current again", result, 0);
}

// Whether the drive under test is TOS's own: TOS hands out handles from 6,
// Hatari's GEMDOS drive from 64, GEMDRIVE from 16384.
static int tos_own_drive(void) {
  int handle = Fcreate("WHOSDRV.TMP", 0);
  int own = (handle >= 0 && handle < 64);
  if (handle >= 0) {
    Fclose(handle);
    Fdelete("WHOSDRV.TMP");
  }
  return own;
}

// Dsetpath with a drive in the path sets that drive's path, whichever drive
// is current, and leaves the current drive's alone. GEMDRIVE routed it by the
// current drive: with its drive current it took a path for another drive and
// changed its own; with another drive current, a path for its drive went to
// TOS. The other drive is one that is not on the machine, so no disk is
// touched. TOS 1.04 to 2.06's own GEMDOS looks the folder up on the current
// drive whatever the path names (its xchdir says so), where TOS 4 and EmuTOS
// look on the drive named; GEMDRIVE does as they do on every TOS.
void test_setpath_routed_by_drive_letter(void) {
  int current_only =
      tos_own_drive() && tos_version() < 0x0400 && !running_emutos();
  int gem_drive = Dgetdrv();
  long map = Drvmap();
  int absent = -1;
  for (int d = 15; d >= 3 && absent < 0; d--)
    if (!(map & (1L << d))) absent = d;
  assert_result("A drive letter that is not on this machine", absent > 0,
                TRUE);
  if (absent < 0) return;

  char original[80] = {0};
  char root[80] = {0};
  char path[80];
  char spec[24];
  Dgetpath(original, 0);
  Ddelete("\\SETPDIR");
  assert_result("Create folder SETPDIR", Dcreate("\\SETPDIR"), 0);
  Dsetpath("\\");
  Dgetpath(root, 0);  // "" from TOS, "\" from GEMDRIVE

  // This drive current, a path for the missing drive: refused (TOS 1.04 to
  // 2.06 find the folder on this drive and accept it), and this drive's path
  // is untouched.
  sprintf(spec, "%c:\\SETPDIR", 'A' + absent);
  int result = Dsetpath(spec);
  print("Dsetpath(\"%s\") with this drive current: %d\r\n", spec, result);
  if (current_only) {
    assert_result("Dsetpath for a missing drive, found on this one", result, 0);
  } else {
    assert_result("Dsetpath for a missing drive is refused", result < 0, TRUE);
  }
  Dgetpath(path, 0);
  assert_result("This drive's path is untouched", strcmp(path, root), 0);

  // A: current, a path for this drive: it is set, and A: stays current.
  sprintf(spec, "%c:\\SETPDIR", 'A' + gem_drive);
  Dsetdrv(0);
  result = Dsetpath(spec);
  int after = Dgetdrv();
  Dgetpath(path, gem_drive + 1);
  Dsetdrv(gem_drive);
  print("Dsetpath(\"%s\") with A: current: %d, path now \"%s\"\r\n", spec,
        result, path);
  assert_result("Dsetpath left A: current", after, 0);
  if (current_only) {
    assert_result("Dsetpath for this drive, looked for on A:", result, -34);
    assert_result("This drive's path is still the root", strcmp(path, root), 0);
  } else {
    assert_result("Dsetpath for this drive with A: current", result, 0);
    assert_result("This drive's path is SETPDIR", strcmp(path, "\\SETPDIR"),
                  0);
  }

  Dsetpath("\\");
  Ddelete("\\SETPDIR");
  Dsetpath(original[0] ? original : "\\");
}

// Dsetpath("") from a folder: Hatari's GEMDOS drive answers 0 and changes
// nothing, and so must the drive under test, leaving the path where it was.
void test_setpath_empty_string(void) {
  char original[80] = {0};
  char before[80] = {0};
  char after[80] = {0};
  Dgetpath(original, 0);
  Ddelete("\\EMPTYP");
  assert_result("Create folder EMPTYP", Dcreate("\\EMPTYP"), 0);
  assert_result("Dsetpath to EMPTYP", Dsetpath("\\EMPTYP"), 0);
  Dgetpath(before, 0);

  int result = Dsetpath("");
  Dgetpath(after, 0);
  print("Dsetpath(\"\") in \"%s\": %d, path now \"%s\"\r\n", before, result,
        after);
  assert_result("Dsetpath(\"\") answers 0", result, 0);
  assert_result("Dsetpath(\"\") leaves the path", strcmp(after, before), 0);

  Dsetpath("\\");
  Ddelete("\\EMPTYP");
  Dsetpath(original[0] ? original : "\\");
}

int run_workdir_tests(int presskey) {
  print("=== GEMDOS Workdir Test Suite ===\n\r");

  test_change_directory_and_getpath();
  if (presskey) press_key("");
  test_change_to_nonexistent_directory();
  if (presskey) press_key("");
  test_return_to_parent_directory();
  if (presskey) press_key("");
  test_query_free_space_on_drive_C();
  if (presskey) press_key("");
  test_query_free_space_on_default_drive();
  if (presskey) press_key("");
  test_get_and_set_drive();
  if (presskey) press_key("");
  test_relative_file_operations_in_current_directory();
  if (presskey) press_key("");
  test_search_keeps_the_current_drive();
  if (presskey) press_key("");
  test_getpath_of_another_current_drive();
  if (presskey) press_key("");
  test_setpath_routed_by_drive_letter();
  if (presskey) press_key("");
  test_setpath_empty_string();
  if (presskey) press_key("");

  print("=== All Workdir tests completed ===\n\r");
  return 0;
}
