#include "folder_listing_tests.h"

#include "test_runner.h"

static DTA dta;

static void cleanup_attrtest_folder(void) {
  Fattrib("ATTRTEST\\VISIBLE.TXT", 1, 0x00);
  Fattrib("ATTRTEST\\HIDDEN.TXT", 1, 0x00);
  Fdelete("ATTRTEST\\VISIBLE.TXT");
  Fdelete("ATTRTEST\\HIDDEN.TXT");
  Ddelete("ATTRTEST");
}

static void cleanup_multidta_folders(void) {
  Fdelete("DTAONE\\A1.TXT");
  Fdelete("DTAONE\\A2.TXT");
  Fdelete("DTATWO\\B1.TXT");
  Fdelete("DTATWO\\B2.TXT");
  Ddelete("DTAONE");
  Ddelete("DTATWO");
}

static void cleanup_dirattr_folder(void) {
  Fdelete("DIRATTR\\FILE.TXT");
  Ddelete("DIRATTR\\SUBDIR");
  Ddelete("DIRATTR");
}

void test_directory_listing_wildcards() {
  Fsetdta(&dta);

  Dcreate("LISTTEST");
  int fd = Fcreate("LISTTEST\\FILE1.TXT", 0);
  Fclose(fd);
  fd = Fcreate("LISTTEST\\FILE2.TXT", 0);
  Fclose(fd);
  fd = Fcreate("LISTTEST\\NOTE.DOC", 0);
  Fclose(fd);

  int result = Fsfirst("LISTTEST\\*.TXT", 0);
  int count = 0;

  while (result == 0) {
    count++;
    result = Fsnext();
  }

  assert_result("List only *.TXT files in LISTTEST", count, 2);

  // Cleanup
  Fdelete("LISTTEST\\FILE1.TXT");
  Fdelete("LISTTEST\\FILE2.TXT");
  Fdelete("LISTTEST\\NOTE.DOC");
  Ddelete("LISTTEST");
}

void test_directory_listing_all_files() {
  Fsetdta(&dta);

  Dcreate("ALLFILES");
  int fd1 = Fcreate("ALLFILES\\A.TXT", 0);
  int fd2 = Fcreate("ALLFILES\\B.TXT", 0);
  int fd3 = Fcreate("ALLFILES\\C.TXT", 0);
  Fclose(fd1);
  Fclose(fd2);
  Fclose(fd3);

  int result = Fsfirst("ALLFILES\\*.*", 0);
  int count = 0;

  while (result == 0) {
    count++;
    result = Fsnext();
  }

  assert_result("List all files in ALLFILES", count, 3);

  // Cleanup
  Fdelete("ALLFILES\\A.TXT");
  Fdelete("ALLFILES\\B.TXT");
  Fdelete("ALLFILES\\C.TXT");
  Ddelete("ALLFILES");
}

void test_directory_listing_empty_folder() {
  Fsetdta(&dta);

  Dcreate("EMPTYDIR");
  int result = Fsfirst("EMPTYDIR\\*.*", 0);

  assert_result("List files in empty folder EMPTYDIR", result, -33);  // EFILNF
  Ddelete("EMPTYDIR");
}

void test_directory_listing_nonexistent_folder() {
  Fsetdta(&dta);
  Dsetpath("\\");
  Ddelete("MISSDIR");

  int result = Fsfirst("MISSDIR\\*.*", 0);
  assert_result("List files in nonexistent folder MISSDIR", result,
                -34);  // EPTHNF
}

void test_directory_listing_by_extension() {
  Fsetdta(&dta);
  Dcreate("EXTTEST");
  int fd1 = Fcreate("EXTTEST\\A.PRG", 0);
  int fd2 = Fcreate("EXTTEST\\B.TXT", 0);
  int fd3 = Fcreate("EXTTEST\\C.PRG", 0);
  Fclose(fd1);
  Fclose(fd2);
  Fclose(fd3);

  int result = Fsfirst("EXTTEST\\*.PRG", 0);
  int count = 0;
  while (result == 0) {
    count++;
    result = Fsnext();
  }
  assert_result("List *.PRG files in EXTTEST", count, 2);

  Fdelete("EXTTEST\\A.PRG");
  Fdelete("EXTTEST\\B.TXT");
  Fdelete("EXTTEST\\C.PRG");
  Ddelete("EXTTEST");
}

// "NAME.*" is any extension of NAME: a program looks for its own files that
// way. GEMDRIVE cut the ".*" and found only a file called NAME.
void test_directory_listing_name_any_extension() {
  Fsetdta(&dta);
  Dcreate("STEMTEST");
  int fd1 = Fcreate("STEMTEST\\PROG.RSC", 0);
  int fd2 = Fcreate("STEMTEST\\PROG.INF", 0);
  int fd3 = Fcreate("STEMTEST\\OTHER.RSC", 0);
  Fclose(fd1);
  Fclose(fd2);
  Fclose(fd3);

  int result = Fsfirst("STEMTEST\\PROG.*", 0);
  int count = 0;
  while (result == 0) {
    count++;
    result = Fsnext();
  }
  assert_result("List PROG.* files in STEMTEST", count, 2);

  Fdelete("STEMTEST\\PROG.RSC");
  Fdelete("STEMTEST\\PROG.INF");
  Fdelete("STEMTEST\\OTHER.RSC");
  Ddelete("STEMTEST");
}

static const char *const noext_files[] = {
    "NOEXTDIR\\PROG",      "NOEXTDIR\\PROG.RSC",    "NOEXTDIR\\PROGX.RSC",
    "NOEXTDIR\\PROGRAM.TXT", "NOEXTDIR\\PR.RSC", "NOEXTDIR\\OTHER"};

// The names a search finds, as ",NAME,NAME.EXT," in the order found, and how
// many.
static int list_names(const char *pattern, char *names, size_t size) {
  int count = 0;
  strcpy(names, ",");
  for (int result = Fsfirst(pattern, 0); result == 0; result = Fsnext()) {
    count++;
    if (strlen(names) + strlen(dta.d_fname) + 2 < size) {
      strcat(names, dta.d_fname);
      strcat(names, ",");
    }
  }
  return count;
}

// GEMDOS reads a pattern as 8.3, so "NAME.*" matches a file called NAME as
// well as NAME.EXT, and not NAMEX.EXT. GEMDRIVE searched FatFs for "NAME.*",
// which needs the dot, and missed the file without an extension.
void test_directory_listing_name_without_extension() {
  char names[96];
  Fsetdta(&dta);
  Dcreate("NOEXTDIR");
  for (unsigned i = 0; i < sizeof(noext_files) / sizeof(noext_files[0]); i++)
    Fclose(Fcreate(noext_files[i], 0));

  int count = list_names("NOEXTDIR\\PROG.*", names, sizeof(names));
  print("PROG.* found %d:%s\r\n", count, names);
  assert_result("PROG.* finds two files", count, 2);
  assert_result("PROG.* finds PROG", strstr(names, ",PROG,") != NULL, TRUE);
  assert_result("PROG.* finds PROG.RSC", strstr(names, ",PROG.RSC,") != NULL,
                TRUE);

  count = list_names("NOEXTDIR\\PR?G.*", names, sizeof(names));
  print("PR?G.* found %d:%s\r\n", count, names);
  assert_result("PR?G.* finds PROG and PROG.RSC", count, 2);
  assert_result("PR?G.* finds PROG", strstr(names, ",PROG,") != NULL, TRUE);

  count = list_names("NOEXTDIR\\PROG", names, sizeof(names));
  assert_result("PROG finds only PROG", count, 1);

  count = list_names("NOEXTDIR\\PROG*.*", names, sizeof(names));
  print("PROG*.* found %d:%s\r\n", count, names);
  assert_result("PROG*.* finds four files", count, 4);

  count = list_names("NOEXTDIR\\*.*", names, sizeof(names));
  assert_result("*.* finds all six", count, 6);

  for (unsigned i = 0; i < sizeof(noext_files) / sizeof(noext_files[0]); i++)
    Fdelete(noext_files[i]);
  Ddelete("NOEXTDIR");
}

void test_listing_with_attributes() {
  Fsetdta(&dta);
  cleanup_attrtest_folder();
  Dcreate("ATTRTEST");
  int fd1 = Fcreate("ATTRTEST\\VISIBLE.TXT", 0);
  int fd2 = Fcreate("ATTRTEST\\HIDDEN.TXT", 0);
  Fclose(fd1);
  Fclose(fd2);
  Fattrib("ATTRTEST\\HIDDEN.TXT", 1, 0x02);  // Set hidden

  int result = Fsfirst("ATTRTEST\\*.*", 0x3);  // Should only list visible
  int count = 0;
  while (result == 0) {
    count++;
    result = Fsnext();
  }
  // Both files: GEMDOS returns normal files whatever the attribute mask says,
  // and the hidden bit only adds hidden ones. Our drive and Hatari's agree.
  assert_result("List visible files in ATTRTEST", count, 2);

  result = Fsfirst("ATTRTEST\\*.*", 0x02);  // List hidden
  count = 0;
  while (result == 0) {
    count++;
    result = Fsnext();
  }
  assert_result("List hidden files in ATTRTEST", count, 2);

  cleanup_attrtest_folder();
}

void test_fsnext_after_end() {
  Fsetdta(&dta);

  Dcreate("NEXTEND");
  int fd = Fcreate("NEXTEND\\ONLY.TXT", 0);
  Fclose(fd);

  int result = Fsfirst("NEXTEND\\*.*", 0);
  assert_result("Fsfirst finds the first file in NEXTEND", result, 0);

  result = Fsnext();
  assert_result("Fsnext reaches end of NEXTEND listing", result, -49);

  result = Fsnext();
  assert_result("Fsnext after end stays at no-more-files", result, -49);

  Fdelete("NEXTEND\\ONLY.TXT");
  Ddelete("NEXTEND");
}

void test_directory_listing_includes_subdirs() {
  int result = 0;
  int count = 0;
  int found_file = FALSE;
  int found_subdir = FALSE;
  int fd = 0;

  Fsetdta(&dta);
  Dsetpath("\\");
  cleanup_dirattr_folder();

  assert_result("Create folder DIRATTR", Dcreate("DIRATTR"), 0);
  assert_result("Create subdirectory DIRATTR\\SUBDIR", Dcreate("DIRATTR\\SUBDIR"),
                0);

  fd = Fcreate("DIRATTR\\FILE.TXT", 0);
  assert_result("Create DIRATTR\\FILE.TXT", fd >= 0, TRUE);
  if (fd >= 0) Fclose(fd);

  result = Fsfirst("DIRATTR\\*.*", 0x10);
  while (result == 0) {
    count++;
    if (strcmp(dta.d_fname, "FILE.TXT") == 0) {
      found_file = TRUE;
    }
    if (strcmp(dta.d_fname, "SUBDIR") == 0) {
      found_subdir = TRUE;
    }
    result = Fsnext();
  }

  assert_result("Directory-inclusive listing finds file in DIRATTR", found_file,
                TRUE);
  assert_result("Directory-inclusive listing finds subdirectory in DIRATTR",
                found_subdir, TRUE);
  assert_result("Directory-inclusive listing returns two entries in DIRATTR",
                count, 2);

  cleanup_dirattr_folder();
}

void test_multiple_dtas_independent_listing() {
  DTA dta_a = {0};
  DTA dta_b = {0};
  char first_a[14] = {0};
  char first_b[14] = {0};
  int fd = 0;
  int result = 0;

  Dsetpath("\\");
  cleanup_multidta_folders();

  result = Dcreate("DTAONE");
  assert_result("Ensure folder DTAONE exists",
                (result == 0 || result == -36), TRUE);

  result = Dcreate("DTATWO");
  assert_result("Ensure folder DTATWO exists",
                (result == 0 || result == -36), TRUE);

  fd = Fcreate("DTAONE\\A1.TXT", 0);
  assert_result("Create DTAONE\\A1.TXT", fd >= 0, TRUE);
  if (fd >= 0) Fclose(fd);

  fd = Fcreate("DTAONE\\A2.TXT", 0);
  assert_result("Create DTAONE\\A2.TXT", fd >= 0, TRUE);
  if (fd >= 0) Fclose(fd);

  fd = Fcreate("DTATWO\\B1.TXT", 0);
  assert_result("Create DTATWO\\B1.TXT", fd >= 0, TRUE);
  if (fd >= 0) Fclose(fd);

  fd = Fcreate("DTATWO\\B2.TXT", 0);
  assert_result("Create DTATWO\\B2.TXT", fd >= 0, TRUE);
  if (fd >= 0) Fclose(fd);

  Fsetdta(&dta_a);
  result = Fsfirst("DTAONE\\A?.TXT", 0);
  assert_result("Fsfirst with DTA A finds first file in DTAONE", result, 0);
  if (result == 0) {
    strcpy(first_a, dta_a.d_fname);
    assert_result("DTA A first file belongs to DTAONE", dta_a.d_fname[0] == 'A',
                  TRUE);
  }

  Fsetdta(&dta_b);
  result = Fsfirst("DTATWO\\B?.TXT", 0);
  assert_result("Fsfirst with DTA B finds first file in DTATWO", result, 0);
  if (result == 0) {
    strcpy(first_b, dta_b.d_fname);
    assert_result("DTA B first file belongs to DTATWO", dta_b.d_fname[0] == 'B',
                  TRUE);
  }

  Fsetdta(&dta_a);
  result = Fsnext();
  assert_result("Fsnext on DTA A resumes DTAONE listing", result, 0);
  if (result == 0) {
    assert_result("DTA A second file belongs to DTAONE",
                  dta_a.d_fname[0] == 'A', TRUE);
    assert_result("DTA A advanced to the second file",
                  strcmp(dta_a.d_fname, first_a) != 0, TRUE);
  }

  Fsetdta(&dta_b);
  result = Fsnext();
  assert_result("Fsnext on DTA B resumes DTATWO listing", result, 0);
  if (result == 0) {
    assert_result("DTA B second file belongs to DTATWO",
                  dta_b.d_fname[0] == 'B', TRUE);
    assert_result("DTA B advanced to the second file",
                  strcmp(dta_b.d_fname, first_b) != 0, TRUE);
  }

  Fsetdta(&dta_a);
  result = Fsnext();
  assert_result("Fsnext on exhausted DTA A reaches end", result, -49);

  Fsetdta(&dta_b);
  result = Fsnext();
  assert_result("Fsnext on exhausted DTA B reaches end", result, -49);

  cleanup_multidta_folders();
}

// A search GEMDRIVE answered marks the DTA as its own, and that mark decides
// who answers Fsnext. When the search ends the DTA keeps its contents: TOS 1.00
// and 1.02 keep a pointer in it, and wiping it made a repeated Fsnext follow a
// null one.
#define GEMDRIVE_DTA_MARK 0xAA555344L

// Which drive is answering: GEMDRIVE hands out handles from 16384, Hatari's
// GEMDOS drive from 64, TOS from 6. The two checks below are about GEMDRIVE's
// own promises (its mark, and keeping the caller's buffer), so they only mean
// something when GEMDRIVE is the one answering.
static int gemdrive_is_answering(void) {
  int handle = Fcreate("WHOAMI.TMP", 0);
  int ours = (handle >= 16384);
  if (handle >= 0) {
    Fclose(handle);
    Fdelete("WHOAMI.TMP");
  }
  return ours;
}
void test_dta_end_of_search_and_marker(void) {
  print("=== DTA at the end of a search ===\r\n");
  static DTA own_dta;
  void *old_dta = (void *)Fgetdta();
  Fsetdta(&own_dta);
  int result = Fsfirst("*.*", 0x10);
  assert_result("Fsfirst on the GEMDRIVE drive", result, 0);
  while (result == 0) result = Fsnext();
  assert_result("The search ends with no more files", result, -49);
  assert_result("A repeated Fsnext says the same", Fsnext(), -49);

  const unsigned char *dta = (const unsigned char *)Fgetdta();
  if (gemdrive_is_answering()) {
    assert_result("The DTA is still marked as GEMDRIVE's",
                  *(const long *)(dta + 2) == GEMDRIVE_DTA_MARK, TRUE);
    assert_result("The DTA was not wiped", dta[30] != 0, TRUE);
  } else {
    print("[SKIP] Another drive answered: its mark and its end-of-search "
          "behaviour are its own\r\n");
  }

  // A search TOS answers takes the same DTA over: it writes its own pattern
  // where the mark was.
  if (Fsfirst("A:\\*.*", 0x10) == 0) {
    assert_result("A TOS search clears the mark",
                  *(const long *)(dta + 2) != GEMDRIVE_DTA_MARK, TRUE);
  } else {
    print("[SKIP] No disk in A:, the TOS-search case did not run\r\n");
  }
  Fsetdta(old_dta);
}

int run_folder_listing_tests(int presskey) {
  // The tests point the DTA at their own locals. Put it back after each one:
  // a DTA left pointing into a dead stack frame is overwritten by whatever
  // runs next, and the search state in it with it.
  void *suite_dta = (void *)Fgetdta();
  print("=== GEMDOS Folder Listing Test Suite ===\n\r");
  test_directory_listing_wildcards();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_directory_listing_all_files();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_directory_listing_empty_folder();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_directory_listing_nonexistent_folder();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_directory_listing_by_extension();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_directory_listing_name_any_extension();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_directory_listing_name_without_extension();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_listing_with_attributes();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_dta_end_of_search_and_marker();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_fsnext_after_end();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_directory_listing_includes_subdirs();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  test_multiple_dtas_independent_listing();
  Fsetdta(suite_dta);
  if (presskey) press_key("");
  print("=== End of GEMDOS Folder Listing Test Suite ===\n\r");
}
