#include "files_tests.h"

#include "test_runner.h"

typedef struct {
  unsigned short time;
  unsigned short date;
} DosDateTime;

static unsigned short dos_make_time(unsigned short hour, unsigned short minute,
                                    unsigned short second) {
  return (unsigned short)(((hour & 0x1F) << 11) | ((minute & 0x3F) << 5) |
                          ((second / 2) & 0x1F));
}

static unsigned short dos_make_date(unsigned short year, unsigned short month,
                                    unsigned short day) {
  return (unsigned short)((((year - 1980) & 0x7F) << 9) |
                          ((month & 0x0F) << 5) | (day & 0x1F));
}

// Whether the drive under test keeps the attribute bits an Atari drive keeps.
// GEMDRIVE does, on FAT. Hatari's GEMDOS drive is a host directory: it maps
// read-only to the write permission and has nowhere to put hidden or system
// (its own source says so). Handles tell them apart: GEMDRIVE hands out
// handles from 16384, Hatari from 64.
static int gemdrive_keeps_attributes(void) {
  int handle = Fcreate("WHOKEEPS.TMP", 0);
  int ours = (handle >= 16384);
  if (handle >= 0) {
    Fclose(handle);
    Fdelete("WHOKEEPS.TMP");
  }
  return ours;
}

static void cleanup_fattrib_test_file(void) {
  Fattrib("FATTR.TXT", 1, 0x00);
  Fdelete("FATTR.TXT");
}

void test_create_write_read_file() {
  int handle = Fcreate("TEST1.TXT", 0);
  assert_result("Create file TEST1.TXT", A_VALID_HANDLE(handle), TRUE);

  const char *msg = "Hello, GEMDOS!!!!!";
  long written = Fwrite(handle, strlen(msg), msg);
  assert_result("Write to TEST1.TXT", written == (long)strlen(msg), 1);

  Fclose(handle);

  handle = Fopen("TEST1.TXT", 0);
  char buffer[32] = {0};
  long read = Fread(handle, written, buffer);
  Fclose(handle);

  assert_result("Read from TEST1.TXT matches written", strcmp(buffer, msg) == 0,
                1);
  Fdelete("TEST1.TXT");
}

void test_write_power_of_two_files() {
  for (int n = 0; n <= 15; ++n) {
    int size = 1 << n;
    char *buffer = malloc(size);
    if (!buffer) {
      print("[FAIL] Failed to allocate write buffer for 2^%d\n\r", n);
      continue;
    }
    for (int i = 0; i < size; ++i) {
      buffer[i] = (char)(i & 0xFF);  // pattern: 0x00 to 0xFF
    }

    char fname[20];
    sprintf(fname, "POW2_%02d.BIN", n);
    int handle = Fcreate(fname, 0);
    if (handle < 0) {
      print("Fcreate %s: %d\r\n", fname, handle);
      assert_result("Create file failed", 0, 1);
      free(buffer);
      continue;
    }

    long written = Fwrite(handle, size, buffer);
    Fclose(handle);

    char testname[64];
    sprintf(testname, "Write file of size 2^%d (%d bytes)", n, size);
    assert_result(testname, written == size, 1);

    handle = Fopen(fname, 0);
    if (handle >= 0) {
      char *readbuf = malloc(size);
      if (!readbuf) {
        print("[FAIL] Failed to allocate read buffer for 2^%d\n\r", n);
        Fclose(handle);
        free(buffer);
        continue;
      }

      long read = Fread(handle, size, readbuf);
      int match = (read == size && memcmp(buffer, readbuf, size) == 0);

      char readtest[64];
      sprintf(readtest, "Verify file 2^%d content matches", n);
      assert_result(readtest, match, 1);

      free(readbuf);
      Fclose(handle);
    } else {
      char err[64];
      sprintf(err, "Open failed for file 2^%d", n);
      assert_result(err, 0, 1);
    }

    Fdelete(fname);
    free(buffer);
  }
}

void test_write_power_of_two_minus_one_files() {
  for (int n = 1; n <= 15; ++n) {
    int size = (1 << n) - 1;
    char *buffer = malloc(size);
    if (!buffer) {
      print("[FAIL] Failed to allocate write buffer for 2^%d - 1\n\r", n);
      continue;
    }
    for (int i = 0; i < size; ++i) {
      buffer[i] = (char)(i & 0xFF);  // pattern: 0x00 to 0xFF
    }

    char fname[24];
    sprintf(fname, "POW2M1%02d.BIN", n);
    int handle = Fcreate(fname, 0);
    if (handle < 0) {
      print("Fcreate %s: %d\r\n", fname, handle);
      assert_result("Create file failed", 0, 1);
      free(buffer);
      continue;
    }

    long written = Fwrite(handle, size, buffer);
    Fclose(handle);

    char testname[64];
    sprintf(testname, "Write file of size 2^%d - 1 (%d bytes)", n, size);
    assert_result(testname, written == size, 1);

    handle = Fopen(fname, 0);
    if (handle >= 0) {
      char *readbuf = malloc(size);
      if (!readbuf) {
        print("[FAIL] Failed to allocate read buffer for 2^%d - 1\n\r", n);
        Fclose(handle);
        free(buffer);
        continue;
      }

      long read = Fread(handle, size, readbuf);
      int match = (read == size && memcmp(buffer, readbuf, size) == 0);

      char readtest[64];
      sprintf(readtest, "Verify file 2^%d - 1 content matches", n);
      assert_result(readtest, match, 1);

      free(readbuf);
      Fclose(handle);
    } else {
      char err[64];
      sprintf(err, "Open failed for file 2^%d - 1", n);
      assert_result(err, 0, 1);
    }

    Fdelete(fname);
    free(buffer);
  }
}

void test_write_files_linear_0_to_32() {
  for (int size = 0; size <= 32; ++size) {
    char *buffer = malloc(size);
    if (!buffer && size > 0) {
      print("[FAIL] Failed to allocate write buffer for size %d\n\r", size);
      continue;
    }
    for (int i = 0; i < size; ++i) {
      buffer[i] = (char)(i & 0xFF);
    }

    char fname[24];
    sprintf(fname, "LNEAR_%02d.BIN", size);
    int handle = Fcreate(fname, 0);
    if (handle < 0) {
      print("Fcreate %s: %d\r\n", fname, handle);
      assert_result("Create file failed", 0, 1);
      free(buffer);
      continue;
    }

    long written = Fwrite(handle, size, buffer);
    Fclose(handle);

    char testname[64];
    sprintf(testname, "Write file of size %d bytes", size);
    assert_result(testname, written == size, 1);

    handle = Fopen(fname, 0);
    if (handle >= 0) {
      char *readbuf = malloc(size);
      if (!readbuf && size > 0) {
        print("[FAIL] Failed to allocate read buffer for size %d\n\r", size);
        Fclose(handle);
        free(buffer);
        continue;
      }

      long read = Fread(handle, size, readbuf);
      int match =
          (read == size && (size == 0 || memcmp(buffer, readbuf, size) == 0));

      char readtest[64];
      sprintf(readtest, "Verify file of %d bytes matches", size);
      assert_result(readtest, match, 1);

      free(readbuf);
      Fclose(handle);
    } else {
      char err[64];
      sprintf(err, "Open failed for file size %d", size);
      assert_result(err, 0, 1);
    }

    Fdelete(fname);
    free(buffer);
  }
}

void test_open_nonexistent_file() {
  int handle = Fopen("NOFILE.TXT", 0);
  assert_result("Open non-existent file", handle < 0, 1);
}

// GEMDOS reads each part of a name as 8.3 and drops the rest: PP's Gamex
// launcher opens "dmalogo.imgg" and gets DMALOGO.IMG.
static void open_cut_name(const char *cut, const char *what) {
  char content[3];
  int handle = Fopen(cut, 0);
  assert_result(what, handle >= 0, TRUE);
  if (handle < 0) return;
  long got = Fread(handle, sizeof(content), content);
  Fclose(handle);
  assert_result("It reads the file", got == 3 && content[0] == 'C', TRUE);
}

void test_open_name_cut_to_8_3() {
  int handle = Fcreate("CUTNAMES.TXT", 0);
  Fwrite(handle, 3, "CUT");
  Fclose(handle);
  open_cut_name("CUTNAMES.TXTX", "Open with too long an extension");
  open_cut_name("CUTNAMESXX.TXT", "Open with too long a name");
  open_cut_name("CUTNAMESXX.TXTXX", "Open with both too long");
  Fdelete("CUTNAMES.TXT");
}

void test_write_empty_file() {
  int handle = Fcreate("EMPTY.TXT", 0);
  long written = Fwrite(handle, 0, "");
  assert_result("Write empty file with zero content", written == 0, TRUE);
  Fclose(handle);
  Fdelete("EMPTY.TXT");
}

void test_write_sizes() {
  char block_32k[32768];
  memset(block_32k, 'A', sizeof(block_32k));

  int handle = Fcreate("SIZES.TXT", 0);
  Fwrite(handle, 1, "T");
  Fwrite(handle, 1, "E");
  Fwrite(handle, 1, "S");
  Fwrite(handle, 1, "T");
  long written = Fwrite(handle, sizeof(block_32k), block_32k);
  assert_result("Write 32KB block", written == 32768, 1);
  Fclose(handle);
  Fdelete("SIZES.TXT");
}

void test_append_mode() {
  int handle = Fcreate("APPEND.TXT", 0);
  Fwrite(handle, 4, "INIT");
  Fclose(handle);

  handle = Fopen("APPEND.TXT", 1);  // write-only
  Fseek(0, handle, 2);              // SEEK_END
  Fwrite(handle, 3, "XYZ");
  Fclose(handle);

  handle = Fopen("APPEND.TXT", 0);
  char buffer[8] = {0};
  Fread(handle, 7, buffer);
  Fclose(handle);

  assert_result("Append data to file", strcmp(buffer, "INITXYZ") == 0, 1);
  Fdelete("APPEND.TXT");
}

void test_tiny_files() {
  int handle = Fcreate("TINY.TXT", 0);
  Fwrite(handle, 1, "A");
  Fclose(handle);

  handle = Fopen("TINY.TXT", 0);
  char buffer[1] = {0};
  long read = Fread(handle, 1, buffer);
  Fclose(handle);

  print("Read tiny file content: '%s', should be 'A'\n", buffer);
  assert_result("Read tiny file", read == 1 && buffer[0] == 'A', 1);

  handle = Fcreate("TINY.TXT", 0);  // recreate
  Fwrite(handle, 2, "BC");
  Fclose(handle);

  handle = Fopen("TINY.TXT", 0);
  char buffer2[16] = {0};
  memset(buffer2, 0, sizeof(buffer2));
  read = Fread(handle, 2, buffer2);
  Fclose(handle);

  print("Read recreated tiny file content: '%s', should be 'BC'\n", buffer2);
  assert_result("Read recreated tiny file",
                read == 2 && strcmp(buffer2, "BC") == 0, 1);

  handle = Fcreate("TINY.TXT", 0);  // recreate again
  Fwrite(handle, 3, "DEF");
  Fclose(handle);

  handle = Fopen("TINY.TXT", 0);
  char buffer3[16] = {0};
  memset(buffer3, 0, sizeof(buffer3));
  read = Fread(handle, 3, buffer3);
  Fclose(handle);

  print("Read recreated tiny file content: '%s', should be 'DEF'\n", buffer3);
  assert_result("Read recreated tiny file again",
                read == 3 && strcmp(buffer3, "DEF") == 0, 1);

  handle = Fcreate("TINY.TXT", 0);  // recreate again
  Fwrite(handle, 4, "GHIJ");
  Fclose(handle);

  handle = Fopen("TINY.TXT", 0);
  char buffer4[16] = {0};
  memset(buffer4, 0, sizeof(buffer4));
  read = Fread(handle, 4, buffer4);
  Fclose(handle);

  print("Read recreated tiny file content: '%s', should be 'GHIJ'\n", buffer4);
  assert_result("Read recreated tiny file again",
                read == 4 && strcmp(buffer4, "GHIJ") == 0, 1);

  Fdelete("TINY.TXT");
}

void test_overwrite_file() {
  int handle = Fcreate("OVER.TXT", 0);
  Fwrite(handle, 6, "OLD123");
  Fclose(handle);

  handle = Fcreate("OVER.TXT", 0);  // recreate, should overwrite
  long written = Fwrite(handle, 3, "NEW");
  Fclose(handle);

  handle = Fopen("OVER.TXT", 0);
  char buffer[8] = {0};
  Fread(handle, 3, buffer);
  Fclose(handle);

  print("Content of OVER.TXT: '%s', should be 'NEW'\n", buffer);
  assert_result("Overwrite existing file", written == 3, 1);
  assert_result("Read after overwrite", strcmp(buffer, "NEW") == 0, 1);
  Fdelete("OVER.TXT");
}

void test_delete_file() {
  int handle = Fcreate("DEL.TXT", 0);
  Fclose(handle);
  int result = Fdelete("DEL.TXT");
  assert_result("Delete file DEL.TXT", result, 0);
}

// What Fdelete answers when it cannot delete, as TOS's xunlink: EFILNF (-33)
// for a missing file, a missing folder and a folder, which Fdelete never
// removes; EACCDN (-36) for a read-only file. GEMDRIVE sent every error as -1.
// TOS 4's GEMDOS answers a missing folder EPTHNF (-34) and a folder EACCDN
// (-36) instead, measured from an ACSI image on TOS 4.04.
void test_delete_errors() {
  int tos4 = tos_version() >= 0x0400;
  assert_result("Delete a missing file", Fdelete("NOFILE.TXT"), -33);
  assert_result("Delete in a missing folder", Fdelete("NODIR\\NOFILE.TXT"),
                tos4 ? -34 : -33);

  Ddelete("DELDIR");
  assert_result("Create folder DELDIR", Dcreate("DELDIR"), 0);
  assert_result("Fdelete of a folder", Fdelete("DELDIR"), tos4 ? -36 : -33);
  assert_result("The folder is still there", Ddelete("DELDIR"), 0);

  int handle = Fcreate("DELRO.TXT", 0);
  Fclose(handle);
  Fattrib("DELRO.TXT", 1, 0x01);
  assert_result("Delete a read-only file DELRO.TXT", Fdelete("DELRO.TXT"), -36);
  Fattrib("DELRO.TXT", 1, 0x00);
  Fdelete("DELRO.TXT");
}

void test_fseek_positions() {
  int handle = Fcreate("SEEK.TXT", 0);
  Fwrite(handle, 5, "12345");

  long pos = Fseek(0, handle, 0);  // SEEK_SET
  assert_result("Seek to start", pos == 0, 1);

  pos = Fseek(0, handle, 2);  // SEEK_END
  assert_result("Seek to end", pos == 5, 1);

  pos = Fseek(-2, handle, 1);  // SEEK_CUR
  assert_result("Seek back 2 from end", pos == 3, 1);

  Fclose(handle);
  Fdelete("SEEK.TXT");
}

// A seek before the start or past the end is refused with ERANGE (-64) and
// leaves the position where it was, as TOS's xlseek does.
void test_fseek_outside_file() {
  int handle = Fcreate("SEEKOUT.TXT", 0);
  Fwrite(handle, 5, "12345");
  Fseek(2, handle, 0);

  assert_result("Seek past the end from the start", Fseek(6, handle, 0), -64);
  assert_result("Seek before the start", Fseek(-1, handle, 0), -64);
  assert_result("Seek past the end from the end", Fseek(1, handle, 2), -64);
  assert_result("Seek before the start from the end", Fseek(-6, handle, 2),
                -64);
  assert_result("Seek past the end from here", Fseek(4, handle, 1), -64);
  assert_result("Seek before the start from here", Fseek(-3, handle, 1), -64);
  assert_result("A refused seek leaves the position", Fseek(0, handle, 1), 2);
  assert_result("Seek to the end itself", Fseek(5, handle, 0), 5);

  Fclose(handle);
  Fdelete("SEEKOUT.TXT");
}

void test_read_after_write_no_close() {
  int handle = Fcreate("RAW.TXT", 0);
  Fwrite(handle, 6, "ABCDEF");
  Fseek(0, handle, 0);

  char buffer[8] = {0};
  Fread(handle, 6, buffer);
  assert_result("Read-after-write without close", strcmp(buffer, "ABCDEF") == 0,
                1);
  Fclose(handle);
  Fdelete("RAW.TXT");
}

void test_truncation_on_recreate() {
  int handle = Fcreate("TRUNC.TXT", 0);
  Fwrite(handle, 10, "ABCDEFGHIJ");
  Fclose(handle);

  handle = Fcreate("TRUNC.TXT", 0);  // recreate
  Fwrite(handle, 3, "XYZ");
  Fclose(handle);

  handle = Fopen("TRUNC.TXT", 0);
  char buffer[12] = {0};
  Fread(handle, 10, buffer);
  Fclose(handle);

  assert_result("Truncate file on recreate", strcmp(buffer, "XYZ") == 0, 1);
  Fdelete("TRUNC.TXT");
}

void test_file_handle_exhaustion() {
  int count = 0;
  int handles[32];
  for (int i = 0; i < 32; ++i) {
    char fname[16];
    sprintf(fname, "TEMP%02d.TXT", i);
    handles[i] = Fcreate(fname, 0);
    if (handles[i] < 0) break;
    count++;
  }
  assert_result("Open many file handles", count >= 8, 1);
  for (int i = 0; i < count; ++i) Fclose(handles[i]);
  /* Every name: an Fcreate that fails for want of a handle can leave its file
     behind (TOS 4.04's own file system does). */
  for (int i = 0; i < 32; ++i) {
    char fname[16];
    sprintf(fname, "TEMP%02d.TXT", i);
    Fdelete(fname);
  }
}

/* A command the ST gives up on too early is sent again, and runs twice: an
   Fopen then leaves a second handle that nothing closes, and a few dozen of
   them fill the table of open files. On a Falcon every other Fopen ran twice
   that way, and the run failed from then on with "no more handles". So one
   file is opened and closed many times, and every open has to succeed. */
void test_opens_answered_once(void) {
  int handle = Fcreate("ROUNDTRP.TMP", 0);
  int failed_at = 0;
  if (handle >= 0) Fclose(handle);
  for (int i = 0; i < 200; i++) {
    handle = Fopen("ROUNDTRP.TMP", 0);
    if (handle < 0) {
      failed_at = i + 1;
      break;
    }
    Fclose(handle);
  }
  assert_result("200 opens and closes of one file, none left open", failed_at,
                0);
  Fdelete("ROUNDTRP.TMP");
}

void test_fseek_overwrite_middle() {
  int handle = Fcreate("MID.TXT", 0);
  Fwrite(handle, 10, "1234567890");
  Fseek(-5, handle, 2);
  Fwrite(handle, 5, "abcde");
  Fclose(handle);

  handle = Fopen("MID.TXT", 0);
  char buffer[16] = {0};
  Fread(handle, 10, buffer);
  Fclose(handle);

  assert_result("Overwrite middle of file", strcmp(buffer, "12345abcde") == 0,
                1);
  Fdelete("MID.TXT");
}

void test_partial_read() {
  int handle = Fcreate("PART.TXT", 0);
  Fwrite(handle, 8, "ABCDEFGH");
  Fseek(0, handle, 0);

  char buf1[4] = {0};
  Fread(handle, 3, buf1);
  char buf2[6] = {0};
  Fread(handle, 5, buf2);

  Fclose(handle);

  assert_result("Partial read 1st chunk", strcmp(buf1, "ABC") == 0, 1);
  assert_result("Partial read 2nd chunk", strcmp(buf2, "DEFGH") == 0, 1);
  Fdelete("PART.TXT");
}

void test_concurrent_handles() {
  int fd = Fcreate("DUAL.TXT", 0);
  Fclose(fd);

  // GEMDRIVE refuses a second writer: FatFs locks the file, and we keep that
  // on purpose. TOS and Hatari's GEMDOS drive allow it, so this is one of the
  // places where we do not follow Hatari.
  int h1 = Fopen("DUAL.TXT", 1);
  int h2 = Fopen("DUAL.TXT", 1);
  if (gemdrive_keeps_attributes()) {
    assert_result("Concurrent write to an open file must fail.", h2, -33);
  } else {
    print("[SKIP] Another drive answered: it allows a second writer, "
          "GEMDRIVE refuses one on purpose\r\n");
  }
  Fwrite(h1, 6, "ONETWO");
  Fclose(h1);

  int r1 = Fopen("DUAL.TXT", 0);
  int r2 = Fopen("DUAL.TXT", 0);
  char buf1[8] = {0};
  Fread(r1, 6, buf1);
  char buf2[8] = {0};
  Fread(r2, 6, buf2);
  Fclose(r1);
  Fclose(r2);

  assert_result("Concurrent read handles file 1", strlen(buf1), 6);
  assert_result("Concurrent read handles file 2", strlen(buf2), 6);
  assert_result("Concurrent read handles file 1 and 2 same content",
                strcmp(buf1, buf2), 0);
  Fdelete("DUAL.TXT");
}

void test_delete_while_open() {
  int h = Fcreate("LOCK.TXT", 0);
  int res = Fdelete("LOCK.TXT");
  if (gemdrive_keeps_attributes()) {
    assert_result("Delete open file should fail", res < 0, 1);
  } else {
    print("[SKIP] Another drive answered: it allows deleting an open file, "
          "GEMDRIVE refuses on purpose\r\n");
  }
  Fclose(h);
  Fdelete("LOCK.TXT");
}

void test_file_rename_roundtrip() {
  int handle = Fcreate("RENOLD.TXT", 0);
  long written = Fwrite(handle, 7, "RENAMED");
  Fclose(handle);
  assert_result("Write RENOLD.TXT before rename", written == 7, 1);

  int result = Frename(0, "RENOLD.TXT", "RENNEW.TXT");
  assert_result("Rename RENOLD.TXT to RENNEW.TXT", result, 0);

  handle = Fopen("RENOLD.TXT", 0);
  assert_result("Open old renamed path should fail", handle, -33);

  handle = Fopen("RENNEW.TXT", 0);
  assert_result("Open RENNEW.TXT after rename", handle >= 0, 1);
  if (handle >= 0) {
    char buffer[16] = {0};
    long read = Fread(handle, 7, buffer);
    Fclose(handle);
    assert_result("Read renamed file content", read == 7, 1);
    assert_result("Renamed file content matches", strcmp(buffer, "RENAMED"),
                  0);
  }

  Fdelete("RENOLD.TXT");
  Fdelete("RENNEW.TXT");
}

void test_file_rename_error_paths() {
  int handle = 0;
  int result = 0;

  Fdelete("RENMISS.TXT");
  Fdelete("RENEXIST.TXT");
  Fdelete("RENDEST.TXT");

  result = Frename(0, "RENMISS.TXT", "RENDEST.TXT");
  assert_result("Rename missing source file should fail", result, -33);

  handle = Fcreate("RENEXIST.TXT", 0);
  assert_result("Create RENEXIST.TXT before rename error test", handle >= 0, 1);
  if (handle >= 0) {
    Fwrite(handle, 6, "SOURCE");
    Fclose(handle);
  }

  handle = Fcreate("RENDEST.TXT", 0);
  assert_result("Create RENDEST.TXT before rename error test", handle >= 0, 1);
  if (handle >= 0) {
    Fwrite(handle, 4, "DEST");
    Fclose(handle);
  }

  result = Frename(0, "RENEXIST.TXT", "RENDEST.TXT");
  assert_result("Rename onto existing destination should fail", result, -36);

  handle = Fopen("RENEXIST.TXT", 0);
  assert_result("Source file still exists after failed rename", handle >= 0, 1);
  if (handle >= 0) {
    Fclose(handle);
  }

  handle = Fopen("RENDEST.TXT", 0);
  assert_result("Destination file still exists after failed rename",
                handle >= 0, 1);
  if (handle >= 0) {
    Fclose(handle);
  }

  Fdelete("RENMISS.TXT");
  Fdelete("RENEXIST.TXT");
  Fdelete("RENDEST.TXT");
}

void test_fattrib_roundtrip() {
  cleanup_fattrib_test_file();
  int handle = Fcreate("FATTR.TXT", 0);
  assert_result("Create FATTR.TXT", handle >= 0, 1);
  Fclose(handle);

  long result = Fattrib("FATTR.TXT", 0, 0);
  assert_result("Inquire attributes of FATTR.TXT", result >= 0, 1);

  // Setting answers with the attributes asked for, as TOS and Hatari do.
  result = Fattrib("FATTR.TXT", 1, 0x01);
  assert_result("Set readonly on FATTR.TXT answers with them", result, 0x01);

  result = Fattrib("FATTR.TXT", 0, 0);
  assert_result("Readonly bit is set on FATTR.TXT", result & 0x03, 0x01);

  result = Fattrib("FATTR.TXT", 1, 0x02);
  assert_result("Set hidden on FATTR.TXT answers with them", result, 0x02);

  result = Fattrib("FATTR.TXT", 0, 0);
  // The hidden bit is a real bit on a FAT drive, as on an Atari. Hatari's
  // drive is a host directory and cannot keep it, so only ask where it can.
  if (gemdrive_keeps_attributes()) {
    assert_result("Hidden bit is set on FATTR.TXT", result & 0x03, 0x02);
  }

  result = Fattrib("FATTR.TXT", 1, 0x03);
  assert_result("Set readonly+hidden on FATTR.TXT answers with them", result,
                0x03);

  result = Fattrib("FATTR.TXT", 0, 0);
  if (gemdrive_keeps_attributes()) {
    assert_result("Readonly+hidden bits are set on FATTR.TXT", result & 0x03,
                  0x03);
  }

  result = Fattrib("FATTR.TXT", 1, 0x00);
  assert_result("Clear readonly+hidden on FATTR.TXT answers with them", result,
                0x00);

  result = Fattrib("FATTR.TXT", 0, 0);
  assert_result("Readonly+hidden bits are cleared on FATTR.TXT", result & 0x03,
                0);

  result = Fdelete("FATTR.TXT");
  assert_result("Delete FATTR.TXT", result, 0);

  result = Fattrib("FATTR.TXT", 0, 0);
  assert_result("Inquire deleted FATTR.TXT should fail", result, -33);

  cleanup_fattrib_test_file();
}

void test_fdatime_roundtrip() {
  int handle = Fcreate("FDTIME.TXT", 0);
  Fwrite(handle, 4, "TIME");
  Fclose(handle);

  handle = Fopen("FDTIME.TXT", 2);
  assert_result("Open FDTIME.TXT read/write", handle >= 0, 1);
  if (handle >= 0) {
    DosDateTime original = {0};
    DosDateTime expected_a = {dos_make_time(13, 25, 10),
                              dos_make_date(2024, 4, 1)};
    DosDateTime set_a = expected_a;
    DosDateTime verify_same_handle_a = {0};
    DosDateTime verify_reopen_a = {0};
    DosDateTime expected_b = {dos_make_time(21, 42, 58),
                              dos_make_date(2025, 12, 31)};
    DosDateTime set_b = expected_b;
    DosDateTime verify_same_handle_b = {0};
    DosDateTime verify_reopen_b = {0};

    int result = Fdatime(&original, handle, 0);
    assert_result("Inquire FDTIME.TXT timestamp", result, 0);

    result = Fdatime(&set_a, handle, 1);
    assert_result("Set FDTIME.TXT timestamp A", result, 0);

    result = Fdatime(&verify_same_handle_a, handle, 0);
    assert_result("Re-inquire FDTIME.TXT timestamp A on same handle", result,
                  0);
    assert_result("FDTIME.TXT time A matches expected on same handle",
                  verify_same_handle_a.time, expected_a.time);
    assert_result("FDTIME.TXT date A matches expected on same handle",
                  verify_same_handle_a.date, expected_a.date);

    result = Fclose(handle);
    assert_result("Close FDTIME.TXT after timestamp A", result, 0);

    handle = Fopen("FDTIME.TXT", 0);
    assert_result("Re-open FDTIME.TXT read-only after timestamp A",
                  handle >= 0, 1);
    if (handle >= 0) {
      result = Fdatime(&verify_reopen_a, handle, 0);
      assert_result("Re-inquire FDTIME.TXT timestamp A after reopen", result,
                    0);
      assert_result("FDTIME.TXT time A matches expected after reopen",
                    verify_reopen_a.time, expected_a.time);
      assert_result("FDTIME.TXT date A matches expected after reopen",
                    verify_reopen_a.date, expected_a.date);
      Fclose(handle);
    }

    handle = Fopen("FDTIME.TXT", 2);
    assert_result("Re-open FDTIME.TXT read/write for timestamp B",
                  handle >= 0, 1);
    if (handle >= 0) {
      result = Fdatime(&set_b, handle, 1);
      assert_result("Set FDTIME.TXT timestamp B", result, 0);

      result = Fdatime(&verify_same_handle_b, handle, 0);
      assert_result("Re-inquire FDTIME.TXT timestamp B on same handle", result,
                    0);
      assert_result("FDTIME.TXT time B matches expected on same handle",
                    verify_same_handle_b.time, expected_b.time);
      assert_result("FDTIME.TXT date B matches expected on same handle",
                    verify_same_handle_b.date, expected_b.date);

      result = Fclose(handle);
      assert_result("Close FDTIME.TXT after timestamp B", result, 0);
    }

    handle = Fopen("FDTIME.TXT", 0);
    assert_result("Final re-open FDTIME.TXT read-only after timestamp B",
                  handle >= 0, 1);
    if (handle >= 0) {
      result = Fdatime(&verify_reopen_b, handle, 0);
      assert_result("Re-inquire FDTIME.TXT timestamp B after reopen", result,
                    0);
      assert_result("FDTIME.TXT time B matches expected after reopen",
                    verify_reopen_b.time, expected_b.time);
      assert_result("FDTIME.TXT date B matches expected after reopen",
                    verify_reopen_b.date, expected_b.date);
      Fclose(handle);
    }
  }

  Fdelete("FDTIME.TXT");
}

// A copy keeps its source's date: write, set the date through the same handle,
// close. The close must not stamp the time it closes over the date set.
void test_fdatime_set_after_write() {
  DosDateTime set_value = {dos_make_time(9, 8, 6), dos_make_date(2023, 7, 14)};
  DosDateTime expected = set_value;
  DosDateTime after_close = {0};

  int handle = Fcreate("FDTWRITE.TXT", 0);
  assert_result("Create FDTWRITE.TXT", handle >= 0, 1);
  if (handle < 0) return;
  Fwrite(handle, 4, "COPY");
  assert_result("Set the date after writing", Fdatime(&set_value, handle, 1),
                0);
  assert_result("Close FDTWRITE.TXT", Fclose(handle), 0);

  handle = Fopen("FDTWRITE.TXT", 0);
  assert_result("Re-open FDTWRITE.TXT", handle >= 0, 1);
  if (handle >= 0) {
    Fdatime(&after_close, handle, 0);
    assert_result("FDTWRITE.TXT date set survives the close", after_close.date,
                  expected.date);
    assert_result("FDTWRITE.TXT time set survives the close", after_close.time,
                  expected.time);
    Fclose(handle);
  }
  Fdelete("FDTWRITE.TXT");
}

void test_fdatime_invalid_handle() {
  int handle = Fcreate("FDTBAD.TXT", 0);
  DosDateTime query = {0};
  DosDateTime set_value = {dos_make_time(10, 20, 30),
                           dos_make_date(2024, 6, 15)};

  assert_result("Create FDTBAD.TXT for invalid-handle test", handle >= 0, 1);
  if (handle >= 0) {
    assert_result("Close FDTBAD.TXT before invalid-handle test", Fclose(handle),
                  0);

    assert_result("Fdatime inquire on closed handle fails",
                  Fdatime(&query, handle, 0), -37);
    assert_result("Fdatime set on closed handle fails",
                  Fdatime(&set_value, handle, 1), -37);
  }

  Fdelete("FDTBAD.TXT");
}

// Fdatime must be routed by its handle, not by the current drive.
void test_fdatime_other_current_drive() {
  int gem_drive = Dgetdrv();
  DosDateTime set_value = {dos_make_time(8, 15, 20), dos_make_date(2023, 3, 3)};
  DosDateTime query = {0};

  int handle = Fcreate("FDTOTHER.TXT", 0);
  assert_result("Create FDTOTHER.TXT", A_VALID_HANDLE(handle), TRUE);
  if (handle >= 0) {
    Fwrite(handle, 4, "TIME");
    Fclose(handle);
  }

  handle = Fopen("FDTOTHER.TXT", 2);
  assert_result("Open FDTOTHER.TXT read/write", A_VALID_HANDLE(handle), TRUE);
  if (handle >= 0) {
    Dsetdrv(0);
    int set_result = Fdatime(&set_value, handle, 1);
    int query_result = Fdatime(&query, handle, 0);
    Dsetdrv(gem_drive);
    assert_result("Fdatime set on GEMDRIVE handle with A: current",
                  set_result, 0);
    assert_result("Fdatime inquire on GEMDRIVE handle with A: current",
                  query_result, 0);
    assert_result("FDTOTHER.TXT time matches with A: current", query.time,
                  set_value.time);
    assert_result("FDTOTHER.TXT date matches with A: current", query.date,
                  set_value.date);
    Fclose(handle);
  }
  Fdelete("FDTOTHER.TXT");

  // A TOS handle while the GEMDRIVE drive is current. Needs a writable disk
  // in A:, so it is skipped without one.
  handle = Fcreate("A:\\FDTTOS.TXT", 0);
  if (handle < 0) {
    print("[SKIP] No writable disk in A:, TOS-handle Fdatime case not run\r\n");
    return;
  }
  DosDateTime tos_query = {0};
  int emulated = Fcreate("FDTRANGE.TXT", 0); /* one from the drive under test */
  if (emulated >= 0) {
    Fclose(emulated);
    Fdelete("FDTRANGE.TXT");
  }
  assert_result("A TOS handle is not one of the drive's", handle < emulated,
                TRUE);
  /* A handle that is not the drive's goes to TOS untouched, so the answer is
     TOS's own: 1.04 and later return 0, TOS 1.00 returns the file's time. What
     is being tested is that the call still works, so anything but an error
     passes. */
  assert_result("Fdatime inquire on TOS handle with GEMDRIVE current",
                Fdatime(&tos_query, handle, 0) >= 0, TRUE);
  Fclose(handle);
  Fdelete("A:\\FDTTOS.TXT");
}

// How much of a loaded program's heap to look at: the start, the middle and the
// last bytes below the top of its TPA. Walking megabytes proves no more.
static int heap_is_dirty(const long *pd) {
  const unsigned char *heap = (const unsigned char *)(pd[6] + pd[7]); /* BSS end */
  long span = pd[1] - (long)heap;                                     /* p_hitpa */
  long starts[3];
  int dirty = 0;

  if (span <= 0) return 0;
  starts[0] = 0;
  starts[1] = span / 2;
  starts[2] = (span > 256) ? span - 256 : 0;
  for (int s = 0; s < 3; s++) {
    for (long i = starts[s]; i < starts[s] + 256 && i < span; i++) {
      if (heap[i]) dirty++;
    }
  }
  return dirty;
}

// A copy of a program with the fastload bit cleared in its header, so the other
// half of the rule can be tested with a real program: bit 0 of PRGFLAGS is the
// low byte of the longword at offset 0x16.
static int copy_without_fastload(const char *from, const char *to) {
  char buffer[512];
  long count;
  int first = TRUE;
  int in = Fopen(from, 0);
  int out;

  if (in < 0) return -1;
  out = Fcreate(to, 0);
  if (out < 0) {
    Fclose(in);
    return -1;
  }
  while ((count = Fread(in, sizeof(buffer), buffer)) > 0) {
    if (first && count > 0x19) {
      buffer[0x19] &= ~1;
      first = FALSE;
    }
    if (Fwrite(out, count, buffer) != count) {
      count = -1;
      break;
    }
  }
  Fclose(in);
  Fclose(out);
  return (count < 0) ? -1 : 0;
}

// A program gets the memory its header asks for, as its TOS's own loader gives
// it: the header's PRGFLAGS are copied into the basepage from GEMDOS $1700
// (TOS 1.62) on, and p_flags is 0 below that - measured with a program TOS
// loads itself, from a floppy. The heap is cleared unless the program asked for
// fastload; TOS 1.00 and 1.02 ignore the flags and always clear it, so this
// expects that of them.
void test_program_loaded_as_its_header_asks(void) {
  print("=== The memory a program's header asks for ===\r\n");
  const char *program = fstests_program();
  unsigned char header[28] = {0};
  long headerFlags = 0;
  int oldGemdos = (int)(Sversion() & 0xFFFF) < 0x1500;
  int flagsCopied = (int)(Sversion() & 0xFFFF) >= 0x1700;
  int handle = Fopen(program, 0);
  long basepage;

  assert_result("Open the program to read its header", A_VALID_HANDLE(handle),
                TRUE);
  if (handle < 0) return;
  assert_result("Read the program header",
                Fread(handle, sizeof(header), header), sizeof(header));
  Fclose(handle);
  memcpy(&headerFlags, header + 0x16, 4); /* PRGFLAGS */

  basepage = Pexec(3, program, "", NULL); /* load it, do not run it */
  assert_result("Load the program without running it", basepage > 0, TRUE);
  if (basepage <= 0) return;
  if (flagsCopied) {
    assert_result("The program's flags reach its basepage",
                  ((const long *)basepage)[10] /* $28 */, headerFlags);
  } else {
    assert_result("Below GEMDOS $1700 p_flags is 0, as TOS leaves it",
                  ((const long *)basepage)[10] /* $28 */, 0);
  }
  if (!(headerFlags & 1L) || oldGemdos) {
    assert_result("The heap this program is given is cleared",
                  heap_is_dirty((const long *)basepage), 0);
  }
  Mfree((void *)basepage);

  /* The same program asking for a cleared heap, whatever the build asked for.
     On TOS 1.00 and 1.02 it changes nothing: they clear it either way. */
  Fdelete("NOFAST.PRG");
  if (copy_without_fastload(program, "NOFAST.PRG") != 0) {
    print("[SKIP] Could not copy the program to clear its fastload bit\r\n");
    return;
  }
  basepage = Pexec(3, "NOFAST.PRG", "", NULL);
  assert_result("Load the copy that asks for a cleared heap", basepage > 0,
                TRUE);
  if (basepage > 0) {
    assert_result("Fastload is clear in the copy's basepage",
                  (int)(((const long *)basepage)[10] & 1L), 0);
    assert_result("The heap the copy is given is cleared",
                  heap_is_dirty((const long *)basepage), 0);
    Mfree((void *)basepage);
  }
  Fdelete("NOFAST.PRG");
}

// TOS closes the files of a process when it ends; GEMDRIVE must do the same
// with its handles. FSTESTS runs itself as a child that creates a file and
// ends without closing it, more times than FatFs has lock entries (32).
// Runs in user mode: Pexec from supervisor mode is not something to rely on.
#define PTERM_CHILD_RUNS 40
void test_handles_closed_on_pterm(void) {
  print("=== Handles closed when their program ends ===\r\n");
  int before = Fcreate("PTERM.TMP", 0);
  assert_result("Create PTERM.TMP", A_VALID_HANDLE(before), TRUE);
  if (before < 0) return;
  Fclose(before);

  // The children write to LOG.TXT too. Under EmuTOS the parent's open handle
  // does not see what they appended, and what it wrote after them was lost:
  // close it while they run, and print() opens it again.
  close_log();
  const char *child = fstests_program();
  long rc = Pexec(0, child, "\011leakchild", NULL);
  int runs = (rc == 0) ? 1 : 0;
  while ((rc == 0) && (runs < PTERM_CHILD_RUNS)) {
    rc = Pexec(0, child, "\011leakchild", NULL);
    if (rc == 0) runs++;
  }
  if (rc != 0) print("Pexec %s returned %ld after %d runs\r\n", child, rc, runs);
  assert_result("Child left a file open and ended, every run", runs,
                PTERM_CHILD_RUNS);

  int after = Fopen("PTERM.TMP", 0);
  assert_result("Next handle is the same as before the children", after,
                before);
  if (after >= 0) Fclose(after);
  Fdelete("PTERM.TMP");
  Fdelete("LEAKCHLD.TMP");
}

// Output redirection into a GEMDRIVE file, as a shell does for "prog > file":
// Fforce(1, handle) with a GEMDRIVE handle, which TOS alone refuses. Nothing is
// printed while stdout is forced, print() would write into the file too.
void test_fforce_onto_gemdrive_file(void) {
  print("=== Standard output forced onto a GEMDRIVE file ===\r\n");
  int handle = Fcreate("FORCE.TXT", 0);
  assert_result("Create FORCE.TXT", A_VALID_HANDLE(handle), TRUE);
  if (handle < 0) return;

  long saved = Fdup(1);
  long forced = Fforce(1, handle);
  long written = Fwrite(1, 6, "PARENT");
  long child = Pexec(0, fstests_program(), "\012forcechild", NULL);
  long restored = Fforce(1, (int)saved);
  Fclose((int)saved);
  Fclose(handle);

  assert_result("Fdup(1) gives a handle", saved >= 0, TRUE);
  assert_result("Fforce(1, GEMDRIVE handle)", forced, 0);
  assert_result("Fwrite(1) while forced", written, 6);
  assert_result("Child writes to the forced stdout", child, 0);
  assert_result("Fforce(1) back to the console", restored, 0);

  char buffer[16] = {0};
  handle = Fopen("FORCE.TXT", 0);
  long got = (handle >= 0) ? Fread(handle, sizeof(buffer) - 1, buffer) : -1;
  if (handle >= 0) Fclose(handle);
  assert_result("FORCE.TXT holds what parent and child wrote", got, 11);
  assert_result("FORCE.TXT content", strcmp(buffer, "PARENTCHILD"), 0);
  Fdelete("FORCE.TXT");

  // Closing the forced standard handle ends the alias: stdout is the console
  // again, and what is written next does not reach the file.
  handle = Fcreate("FORCE.TXT", 0);
  if (handle < 0) return;
  saved = Fdup(1);
  Fforce(1, handle);
  written = Fwrite(1, 6, "BEFORE");
  long closed = Fclose(1);
  Fwrite(1, 2, "\r\n");
  Fforce(1, (int)saved);
  Fclose((int)saved);
  Fclose(handle);

  assert_result("Fwrite(1) while forced, again", written, 6);
  assert_result("Fclose(1) of the forced handle", closed, 0);
  handle = Fopen("FORCE.TXT", 0);
  got = (handle >= 0) ? Fread(handle, sizeof(buffer) - 1, buffer) : -1;
  if (handle >= 0) Fclose(handle);
  assert_result("Nothing reaches the file after Fclose(1)", got, 6);
  Fdelete("FORCE.TXT");
}

// The relocation table follows the symbol table, which can have an odd size
// (an STDL build carries one of 50,855 bytes); the loader must not read the
// table's first offset with a long access there, an address error on a 68000.
// The program is written here: eight bytes of text with one longword at offset
// 2 to relocate, a one-byte symbol table, then the relocation table. It is
// loaded, not run.
void test_program_with_odd_symbol_table(void) {
  static const unsigned char program[] = {
      0x60, 0x1A,                         // magic
      0x00, 0x00, 0x00, 0x08,             // text
      0x00, 0x00, 0x00, 0x00,             // data
      0x00, 0x00, 0x00, 0x00,             // bss
      0x00, 0x00, 0x00, 0x01,             // symbols: one byte
      0x00, 0x00, 0x00, 0x00,             // reserved
      0x00, 0x00, 0x00, 0x01,             // PRGFLAGS: fastload
      0x00, 0x00,                         // relocate
      0x4E, 0x71,                         // nop
      0x00, 0x00, 0x00, 0x10,             // relocated: text + $10
      0x4E, 0x75,                         // rts
      0x00,                               // the symbol table
      0x00, 0x00, 0x00, 0x02,             // first fixup at text + 2
      0x00};                              // end of the table
  print("=== A program with an odd-sized symbol table ===\r\n");
  Fdelete("ODDSYM.PRG");
  int handle = Fcreate("ODDSYM.PRG", 0);
  assert_result("Create ODDSYM.PRG", A_VALID_HANDLE(handle), TRUE);
  if (handle < 0) return;
  long written = Fwrite(handle, (long)sizeof(program), (void *)program);
  Fclose(handle);
  assert_result("Write ODDSYM.PRG", written, (long)sizeof(program));

  long basepage = Pexec(3, "ODDSYM.PRG", "", NULL); /* load it, do not run it */
  assert_result("Load ODDSYM.PRG", basepage > 0, TRUE);
  if (basepage > 0) {
    long text = ((const long *)basepage)[2]; /* p_tbase */
    assert_result("Its longword is relocated",
                  *(const long *)(text + 2) == text + 0x10, TRUE);
    Mfree((void *)basepage);
  }
  Fdelete("ODDSYM.PRG");
}

// A program on the GEMDRIVE drive must start whatever the current drive is:
// Pexec is routed by the program's name, not by the current drive.
void test_pexec_from_another_current_drive(void) {
  print("=== Pexec routed by the program's name ===\r\n");
  int gem_drive = Dgetdrv();
  char path[32];
  const char *program = fstests_program();
  sprintf(path, "%c:%s%s", 'A' + gem_drive, program[0] == '\\' ? "" : "\\",
          program);

  Dsetdrv(0); /* A: */
  long rc = Pexec(0, path, "\012forcechild", NULL);
  int after = Dgetdrv();
  Dsetdrv(gem_drive);

  assert_result("A GEMDRIVE program starts with another drive current", rc, 0);
  assert_result("Pexec left the current drive alone", after, 0);
}

void test_eof_and_closed_handle_behavior() {
  int handle = Fcreate("EOFCLOSE.TXT", 0);
  Fwrite(handle, 5, "ABCDE");
  Fclose(handle);

  handle = Fopen("EOFCLOSE.TXT", 0);
  assert_result("Open EOFCLOSE.TXT for EOF checks", handle >= 0, 1);
  if (handle >= 0) {
    char buffer[8] = {0};
    char eof_buffer[4] = {0};
    long read = Fread(handle, 8, buffer);
    assert_result("Read to EOF returns short length", read, 5);
    assert_result("Read to EOF content matches", strcmp(buffer, "ABCDE"), 0);

    read = Fread(handle, 3, eof_buffer);
    assert_result("Read past EOF returns zero", read, 0);

    assert_result("Close EOFCLOSE.TXT handle", Fclose(handle), 0);
    assert_result("Close EOFCLOSE.TXT handle twice fails", Fclose(handle), -37);

    read = Fread(handle, 1, buffer);
    assert_result("Read from closed handle fails", read, -37);

    long pos = Fseek(0, handle, 0);
    assert_result("Seek on closed handle fails", pos, -37);
  }

  Fdelete("EOFCLOSE.TXT");
}

// What GEMDOS gives back: every register but d0 as it got it to a caller in
// supervisor mode, and all but a0 to one in user mode (TOS 1.04 and 2.06 alike,
// measured from a floppy under Hatari with no drive emulation in front of
// GEMDOS). Callers count on it - the desktop's Esc, in supervisor mode, reads
// the disk vectors through an a0 it set before two GEMDOS calls - so a hook in
// front of GEMDOS must do the same, for the calls it takes and for those it
// passes on. Each call is made from assembler with d1-d7/a0-a6 set to known
// values, and what comes back is compared.
long regs_call_words, regs_call_bytes, regs_d0, regs_sp;
long regs_before[14], regs_after[14], regs_saved[15];
void gemdos_regs_call(void);
__asm__(
    "_gemdos_regs_call:\n"
    "  movem.l d0-d7/a0-a6,_regs_saved\n"
    "  move.l sp,_regs_sp\n"
    "  move.l _regs_call_words,a0\n"
    "  move.l _regs_call_bytes,d0\n"
    "  lea 0(a0,d0.l),a1\n"
    "1:move.w -(a1),-(sp)\n"
    "  subq.l #2,d0\n"
    "  bne.s 1b\n"
    "  movem.l _regs_before,d1-d7/a0-a6\n"
    "  trap #1\n"
    "  movem.l d1-d7/a0-a6,_regs_after\n"
    "  move.l d0,_regs_d0\n"
    "  move.l _regs_sp,sp\n"
    "  movem.l _regs_saved,d0-d7/a0-a6\n"
    "  rts\n");

static int registers_from_supervisor;

static long call_keeping_registers(const char *what, const unsigned short *words,
                                   int count) {
  static const char *const names[14] = {"d1", "d2", "d3", "d4", "d5",
                                        "d6", "d7", "a0", "a1", "a2",
                                        "a3", "a4", "a5", "a6"};
  char changed[64] = {0};
  char name[96];
  sprintf(name, "%s, from %s mode", what,
          registers_from_supervisor ? "supervisor" : "user");
  for (int i = 0; i < 14; i++)
    regs_before[i] = 0x5A000000L | ((long)(i + 1) << 16) | 0x2460L;
  regs_call_words = (long)words;
  regs_call_bytes = count * 2;
  gemdos_regs_call();
  for (int i = 0; i < 14; i++) {
    if (regs_after[i] != regs_before[i] &&
        (registers_from_supervisor || i != 7 /* a0 */)) {
      strcat(changed, " ");
      strcat(changed, names[i]);
    }
  }
  if (changed[0]) print("%s: changed%s\r\n", name, changed);
  assert_result(name, changed[0] == 0, TRUE);
  return regs_d0;
}

static void register_calls(void) {
  const char *program = fstests_program();
  long address = (long)program;
  unsigned short open_call[4] = {0x3D, (unsigned short)(address >> 16),
                                 (unsigned short)address, 0};
  unsigned short version_call[1] = {0x30};
  long handle =
      call_keeping_registers("Fopen of a file on this drive", open_call, 4);
  if (handle >= 0) {
    unsigned short close_call[2] = {0x3E, (unsigned short)handle};
    call_keeping_registers("Fclose of it", close_call, 2);
  }
  call_keeping_registers("Sversion, which no hook takes", version_call, 1);
  long block = (long)Malloc(64);
  if (block > 0) {
    unsigned short free_call[3] = {0x49, (unsigned short)(block >> 16),
                                   (unsigned short)block};
    call_keeping_registers("Mfree", free_call, 3);
    call_keeping_registers("The call after an Mfree", version_call, 1);
  }
}

static long register_calls_in_supervisor(void) {
  registers_from_supervisor = TRUE;
  register_calls();
  registers_from_supervisor = FALSE;
  return 0;
}

void test_gemdos_keeps_registers(void) {
  print("=== GEMDOS keeps the caller's registers ===\r\n");
  register_calls();
  Supexec(register_calls_in_supervisor);
}

// A drive that is not on this machine (not in Drvmap), D: to P:, or -1.
static int absent_drive(void) {
  long map = Drvmap();
  for (int d = 15; d >= 3; d--)
    if (!(map & (1L << d))) return d;
  return -1;
}

static int file_there(const char *name) {
  int handle = Fopen(name, 0);
  if (handle >= 0) Fclose(handle);
  return handle >= 0;
}

// Frename(0, src, dst) from assembler, with every register set to a known
// value and a4 to the given name: GEMDRIVE once chose Frename's drive from
// whatever the caller had in a4, not from the source name. Also checks the
// call gave the registers back (a0 aside: GEMDOS changes it for user mode).
static long frename_with_a4(const char *what, const char *src,
                            const char *dst, const char *a4) {
  unsigned short call[6] = {0x56,
                            0,
                            (unsigned short)((long)src >> 16),
                            (unsigned short)(long)src,
                            (unsigned short)((long)dst >> 16),
                            (unsigned short)(long)dst};
  char name[96];
  int kept = TRUE;
  for (int i = 0; i < 14; i++)
    regs_before[i] = 0x5A000000L | ((long)(i + 1) << 16) | 0x2460L;
  regs_before[11] = (long)a4;
  regs_call_words = (long)call;
  regs_call_bytes = sizeof(call);
  gemdos_regs_call();
  for (int i = 0; i < 14; i++)
    if (i != 7 && regs_after[i] != regs_before[i]) kept = FALSE;
  sprintf(name, "%s: registers kept", what);
  assert_result(name, kept, TRUE);
  print("%s: %ld\r\n", what, regs_d0);
  return regs_d0;
}

// Frename is routed by its source name, as every other call with a name, and
// never by what the caller left in a4: a4 here names another drive, this
// drive, or nothing with a drive in it.
void test_file_rename_routed_by_source_name(void) {
  int gem_drive = Dgetdrv();
  int absent = absent_drive();
  static char a4_this[8], a4_absent[8], src[24], dst[24];
  static char absent_src[24], absent_dst[24];
  static const char a4_no_drive[] = "NODRIVE";

  print("=== Frename routed by its source name ===\r\n");
  assert_result("A drive letter that is not on this machine", absent > 0,
                TRUE);
  if (absent <= 0) return;
  sprintf(a4_this, "%c:\\", 'A' + gem_drive);
  sprintf(a4_absent, "%c:\\", 'A' + absent);
  sprintf(src, "%c:\\FRNSRC.TXT", 'A' + gem_drive);
  sprintf(dst, "%c:\\FRNDST.TXT", 'A' + gem_drive);
  sprintf(absent_src, "%c:\\FRNDST.TXT", 'A' + absent);
  sprintf(absent_dst, "%c:\\FRNSRC.TXT", 'A' + absent);

  Fdelete("FRNSRC.TXT");
  Fdelete("FRNDST.TXT");
  int handle = Fcreate("FRNSRC.TXT", 0);
  assert_result("Create FRNSRC.TXT", A_VALID_HANDLE(handle), TRUE);
  if (handle < 0) return;
  Fwrite(handle, 6, "SOURCE");
  Fclose(handle);

  // This drive's names, a4 on a drive that is not there.
  assert_result("Frename on this drive, a4 on another drive",
                frename_with_a4("Frename on this drive, a4 another drive", src,
                                dst, a4_absent),
                0);
  assert_result("FRNDST.TXT there after the rename", file_there("FRNDST.TXT"),
                TRUE);
  assert_result("FRNSRC.TXT gone after the rename", file_there("FRNSRC.TXT"),
                FALSE);

  // Names without a drive, this drive current, a4 on another drive.
  assert_result("Frename of names without a drive, a4 on another drive",
                frename_with_a4("Frename without a drive, a4 another drive",
                                "FRNDST.TXT", "FRNSRC.TXT", a4_absent),
                0);
  assert_result("FRNSRC.TXT there after the rename back",
                file_there("FRNSRC.TXT"), TRUE);

  // This drive's names, A: current, a4 on a name without a drive.
  Dsetdrv(0);
  long rc = frename_with_a4("Frename on this drive, A: current", src, dst,
                            a4_no_drive);
  int after = Dgetdrv();
  Dsetdrv(gem_drive);
  assert_result("Frename on this drive with A: current", rc, 0);
  assert_result("Frename left the current drive alone", after, 0);
  assert_result("FRNDST.TXT there after the rename with A: current",
                file_there("FRNDST.TXT"), TRUE);

  // Names on a drive that is not there, a4 on this drive: GEMDOS's answer,
  // EPTHNF (-34) on TOS 1.04 to 4.04 and EmuTOS alike, and nothing renamed
  // on this drive.
  assert_result("Frename on a missing drive, a4 on this drive",
                frename_with_a4("Frename on a missing drive, a4 this drive",
                                absent_src, absent_dst, a4_this),
                -34);
  assert_result("FRNDST.TXT untouched by the missing drive's rename",
                file_there("FRNDST.TXT"), TRUE);
  assert_result("No FRNSRC.TXT from the missing drive's rename",
                file_there("FRNSRC.TXT"), FALSE);

  Fdelete("FRNSRC.TXT");
  Fdelete("FRNDST.TXT");
}

int run_files_tests(int presskey) {
  print("=== GEMDOS Files Test Suite ===\n\r");

  test_tiny_files();
  if (presskey) press_key("");
  test_delete_while_open();
  if (presskey) press_key("");
  test_concurrent_handles();
  if (presskey) press_key("");
  test_fseek_positions();
  if (presskey) press_key("");
  test_fseek_outside_file();
  if (presskey) press_key("");
  test_fseek_overwrite_middle();
  if (presskey) press_key("");
  test_open_nonexistent_file();
  test_open_name_cut_to_8_3();
  if (presskey) press_key("");
  test_write_empty_file();
  if (presskey) press_key("");
  test_create_write_read_file();
  if (presskey) press_key("");
  test_write_sizes();
  if (presskey) press_key("");
  test_append_mode();
  if (presskey) press_key("");
  test_overwrite_file();
  if (presskey) press_key("");
  test_delete_file();
  if (presskey) press_key("");
  test_delete_errors();
  if (presskey) press_key("");
  test_read_after_write_no_close();
  if (presskey) press_key("");
  test_truncation_on_recreate();
  if (presskey) press_key("");
  test_file_handle_exhaustion();
  if (presskey) press_key("");
  test_opens_answered_once();
  if (presskey) press_key("");
  test_partial_read();
  if (presskey) press_key("");
  test_file_rename_roundtrip();
  if (presskey) press_key("");
  test_file_rename_error_paths();
  if (presskey) press_key("");
  test_file_rename_routed_by_source_name();
  if (presskey) press_key("");
  test_fattrib_roundtrip();
  if (presskey) press_key("");
  test_fdatime_roundtrip();
  if (presskey) press_key("");
  test_fdatime_set_after_write();
  if (presskey) press_key("");
  test_fdatime_invalid_handle();
  if (presskey) press_key("");
  test_fdatime_other_current_drive();
  if (presskey) press_key("");
  test_eof_and_closed_handle_behavior();
  if (presskey) press_key("");
  test_write_power_of_two_files();
  if (presskey) press_key("");
  test_write_power_of_two_minus_one_files();
  if (presskey) press_key("");
  test_write_files_linear_0_to_32();
  if (presskey) press_key("");

  print("=== All Files tests completed ===\n\r");
  return 0;
}
