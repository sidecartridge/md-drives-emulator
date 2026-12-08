/**
 * File: gemdrive.c
 * Author: Diego Parrilla Santamaría
 * Date: November 2023-April 2025
 * Copyright: 2023 2025 - GOODDATA LABS SL
 * Description: Emulate GEMDOS hard disk driver
 */

#include "gemdrive.h"

#include <assert.h>
#include <stdlib.h>

// The GEMDOS calls
const char *GEMDOS_CALLS[93] = {
    "Pterm0",    // 0x00
    "Conin",     // 0x01
    "Cconout",   // 0x02
    "Cauxin",    // 0x03
    "Cauxout",   // 0x04
    "Cprnout",   // 0x05
    "Crawio",    // 0x06
    "Crawcin",   // 0x07
    "Cnecin",    // 0x08
    "Cconws",    // 0x09
    "Cconrs",    // 0x0A
    "Cconis",    // 0x0B
    "",          // 0x0C
    "",          // 0x0D
    "Dsetdrv",   // 0x0E
    "",          // 0x0F
    "Cconos",    // 0x10
    "Cprnos",    // 0x11
    "Cauxis",    // 0x12
    "Cauxos",    // 0x13
    "Maddalt",   // 0x14
    "",          // 0x15
    "",          // 0x16
    "",          // 0x17
    "",          // 0x18
    "Dgetdrv",   // 0x19
    "Fsetdta",   // 0x1A
    "",          // 0x1B
    "",          // 0x1C
    "",          // 0x1D
    "",          // 0x1E
    "",          // 0x1F
    "Super",     // 0x20
    "",          // 0x21
    "",          // 0x22
    "",          // 0x23
    "",          // 0x24
    "",          // 0x25
    "",          // 0x26
    "",          // 0x27
    "",          // 0x28
    "",          // 0x29
    "Tgetdate",  // 0x2A
    "Tsetdate",  // 0x2B
    "Tgettime",  // 0x2C
    "Tsettime",  // 0x2D
    "",          // 0x2E
    "Fgetdta",   // 0x2F
    "Sversion",  // 0x30
    "Ptermres",  // 0x31
    "",          // 0x32
    "",          // 0x33
    "",          // 0x34
    "",          // 0x35
    "Dfree",     // 0x36
    "",          // 0x37
    "",          // 0x38
    "Dcreate",   // 0x39
    "Ddelete",   // 0x3A
    "Dsetpath",  // 0x3B
    "Fcreate",   // 0x3C
    "Fopen",     // 0x3D
    "Fclose",    // 0x3E
    "Fread",     // 0x3F
    "Fwrite",    // 0x40
    "Fdelete",   // 0x41
    "Fseek",     // 0x42
    "Fattrib",   // 0x43
    "Mxalloc",   // 0x44
    "Fdup",      // 0x45
    "Fforce",    // 0x46
    "Dgetpath",  // 0x47
    "Malloc",    // 0x48
    "Mfree",     // 0x49
    "Mshrink",   // 0x4A
    "Pexec",     // 0x4B
    "Pterm",     // 0x4C
    "",          // 0x4D
    "Fsfirst",   // 0x4E
    "Fsnext",    // 0x4F
    "",          // 0x50
    "",          // 0x51
    "",          // 0x52
    "",          // 0x53
    "",          // 0x54
    "",          // 0x55
    "Frename",   // 0x56
    "Fdatime",   // 0x57
    "",          // 0x58
    "",          // 0x59
    "",          // 0x5A
    "",          // 0x5B
    "Flock",     // 0x5C
};

const uint8_t BLACKLISTED_GEMDOS_CALLS[52] = {
    //    0x00, // "Pterm0",
    0x01,  // "Conin"
    0x02,  // "Cconout"
    0x03,  // "Cauxin"
    0x04,  // "Cauxout"
    0x05,  // "Cprnout"
    0x06,  // "Crawio"
    0x07,  // "Crawcin"
    0x08,  // "Cnecin"
    0x09,  // "Cconws"
    0x0A,  // "Cconrs"
    0x0B,  // "Cconis"
    //    0x0E, // "Dsetdrv"
    0x10,  // "Cconos"
    0x11,  // "Cprnos"
    0x12,  // "Cauxis"
    0x13,  // "Cauxos"
           //    0x14, // "Maddalt"
           //    0x1A, // "Fsetdta"
           //    0x20, // "Super"
           //    0x2A, // "Tgetdate"
           //    0x2B, // "Tsetdate"
           //    0x2C, // "Tgettime"
           //    0x2D, // "Tsettime"
           //    0x2F, // "Fgetdta"
           //    0x30, // "Sversion"
           //    0x31, // "Ptermres"
           //    0x36, // "Dfree"
           //    0x39, // "Dcreate"
           //    0x3A, // "Ddelete"
           //    0x3B, // "Dsetpath"
           //    0x3C, // "Fcreate"
           //    0x3D, // "Fopen"
           //    0x3E, // "Fclose"
           //    0x3F, // "Fread"
           //    0x40, // "Fwrite"
           //    0x41, // "Fdelete"
           //    0x42, // "Fseek"
           //    0x43, // "Fattrib"
           //    0x44, // "Mxalloc"
           //    0x45, // "Fdup"
           //    0x46, // "Fforce"
           //    0x47, // "Dgetpath"
           //    0x48, // "Malloc"
           //    0x49, // "Mfree"
           //    0x4A, // "Mshrink"
           //    0x4B, // "Pexec"
           //    0x4C, // "Pterm"
           //    0x4E, // "Fsfirst"
           //    0x4F, // "Fsnext"
           //    0x56, // "Frename"
           //    0x57, // "Fdatime"
           //    0x5C, // "Flock"
};

static FATFS filesys;

// Let's substitute the flags
static char hdFolder[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
static char drive = 'C';
static uint32_t driveNum = 0;

// Save Dsetpath variables
static char dpathStr[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};

// Save Fsetdta variables
// Single linked list of DTAs (no hash table, no static pool)
static DTANode *dtaHead = NULL;

// Structures to store the file descriptors
static FileDescriptors *fdescriptors =
    NULL;  // Initialize the head of the list to NULL

// Pexec structures
static PD *pexec_pd = NULL;
static ExecHeader *pexec_exec_header = NULL;

static bool isTrue(const char *value) {
  if ((value == NULL) || (value[0] == '\0')) {
    return false;
  }
  if ((value[0] == 't') || (value[0] == 'T') || (value[0] == 'y') ||
      (value[0] == 'Y') || (value[0] == '1')) {
    return true;
  }
  return false;
}

// Erase the values in the DTA transfer area
static void __not_in_flash_func(nullifyDTA)(uintptr_t mem) {
  // defensive overflow guard
  const uint32_t off = GEMDRIVE_DTA_TRANSFER;
  const uint32_t size = DTA_SIZE_ON_ST;

  if (mem > UINT32_MAX - off || mem + off > UINT32_MAX - size) {
    // out-of-range; nothing to do or add an assertion
    DPRINTF("nullifyDTA: out-of-range memory address\n");
    return;
  }

  // do pointer arithmetic via uintptr_t, then cast to (void*)
  uintptr_t base = (uintptr_t)mem + (uintptr_t)off;
  memset((void *)base, 0, size);
}

// Helpers: allocate/release from pool
static DTANode *dta_node_alloc(void) {
  DTANode *n = (DTANode *)malloc(sizeof(DTANode));
  if (!n) return NULL;
  memset(n, 0, sizeof *n);
  return n;
}

static void __not_in_flash_func(dta_node_free)(DTANode *n) {
  if (!n) return;

  // DTANode owns 'dj' and 'pat'. Ensure DIR is closed and dj->pat is detached
  // before freeing to avoid dangling pointers and FS state leaks.
  if (n->dj) {
    // Detach DIR's internal pattern pointer first
    n->dj->pat = NULL;
    // Close directory if it was opened; ignore errors on cleanup
    (void)f_closedir(n->dj);
    free(n->dj);
    n->dj = NULL;
  }
  if (n->pat) {
    free(n->pat);
    n->pat = NULL;
  }
  free(n);
}

// Hash no longer used; keep stub for potential diagnostics
static inline size_t __not_in_flash_func(hash)(uint32_t x) { return x; }

// Insert function (allocates DTA node and prepends to list). Returns -2 on
// duplicate key
static int __not_in_flash_func(insertDTA)(uint32_t key, uint32_t owner) {
  for (DTANode *p = dtaHead; p; p = p->next) {
    if (p->key == key) return -2;  // already exists
  }
  DTANode *n = dta_node_alloc();
  if (!n) return -1;
  n->key = key;
  n->owner = owner;
  n->attribs = 0xFFFFFFFF;
  memset(&n->data, 0, sizeof n->data);
  n->dj = NULL;
  n->pat = NULL;
  n->next = dtaHead;
  dtaHead = n;
  return 0;
}

// Lookup function
static DTANode *__not_in_flash_func(lookupDTA)(uint32_t key) {
  for (DTANode *p = dtaHead; p; p = p->next) {
    if (p->key == key) {
      // Keep DIR's pattern pointer mirrored to node's owned 'pat'. Callers
      // must not free 'pat'; it is released centrally by dta_node_free().
      if (p->dj && p->dj->pat != p->pat) p->dj->pat = p->pat;
      return p;
    }
  }
  return NULL;
}

// Release (remove) function
static void __not_in_flash_func(releaseDTA)(uint32_t key) {
  DTANode *p = dtaHead, *prev = NULL;
  while (p) {
    if (p->key == key) {
      if (prev)
        prev->next = p->next;
      else
        dtaHead = p->next;
      dta_node_free(p);
      return;
    }
    prev = p;
    p = p->next;
  }
}

// Release every search a process left behind. Returns how many there were.
static int __not_in_flash_func(releaseDTAsOfOwner)(uint32_t owner) {
  int released = 0;
  DTANode *p = dtaHead, *prev = NULL;
  while (p) {
    DTANode *next = p->next;
    if (p->owner == owner) {
      if (prev)
        prev->next = next;
      else
        dtaHead = next;
      dta_node_free(p);
      released++;
    } else {
      prev = p;
    }
    p = next;
  }
  return released;
}

// Count the number of elements
static unsigned int __not_in_flash_func(countDTA)(void) {
  unsigned cnt = 0;
  for (DTANode *p = dtaHead; p; p = p->next) ++cnt;
  return cnt;
}

// Initialize the hash table
static void __not_in_flash_func(initializeDTAHashTable)() { dtaHead = NULL; }

// Clean the hash table
static void __not_in_flash_func(cleanDTAHashTable)(void) {
  DTANode *p = dtaHead;
  while (p) {
    DTANode *nx = p->next;
    dta_node_free(p);
    p = nx;
  }
  dtaHead = NULL;
}

// Returns the length of NAME when the pattern was "NAME.*" and is now "NAME*",
// for nameBeyondStem(); 0 otherwise.
static size_t __not_in_flash_func(searchPath2ST)(
    const char *fspec_str,
    char *internal_path,  // caller must ensure this is at least
                          // 2*GEMDRIVE_MAX_FOLDER_LENGTH
    char *path_forwardslash, char *name_pattern) {
  char drive[4] = {0};  // room for "C:" + nul or longer labels
  char tmp_path[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};

  sdcard_splitFullpath(fspec_str, drive, path_forwardslash, name_pattern);

  // safe concat: check for overflow
  if (snprintf(tmp_path, sizeof(tmp_path), "%s%s", drive, path_forwardslash) >=
      (int)sizeof(tmp_path)) {
    // handle overflow (e.g. return error)
  }

  sdcard_back2ForwardSlash(path_forwardslash);

  // build the internal Path: caller-supplied buffer must be big enough!
  if (snprintf(internal_path, GEMDRIVE_FATFS_MAX_FOLDER_LENGTH, "%s/%s",
               hdFolder,
               path_forwardslash) >= GEMDRIVE_FATFS_MAX_FOLDER_LENGTH) {
    // handle overflow
    DPRINTF("ERROR: Internal path buffer overflow\n");
  }

  // collapse any "//" safely, including the nul terminator
  char *p = internal_path;
  while ((p = strstr(p, "//")) != NULL) {
    memmove(p, p + 1, strlen(p + 1) + 1);
  }

  // Strip a trailing ".*" only after a '*': FatFs's '*' matches the dot too,
  // so "*.*" cut to "*" also finds folders and names without an extension.
  // "NAME.*" cut to "NAME" found nothing but a file called NAME, and missed
  // NAME.TXT.
  size_t np_len = strlen(name_pattern);
  if (np_len >= 3 && name_pattern[np_len - 1] == '*' &&
      name_pattern[np_len - 2] == '.' && name_pattern[np_len - 3] == '*') {
    name_pattern[np_len - 2] = '\0';
  }

  // strip leading slash or backslash
  if (name_pattern[0] == '/' || name_pattern[0] == '\\') {
    memmove(name_pattern, name_pattern + 1, strlen(name_pattern + 1) + 1);
  }

  // GEMDOS matches "NAME.*" to a file called NAME as well as to NAME.TXT;
  // FatFs needs the dot. Search for "NAME*" and let nameBeyondStem() drop
  // NAMEX.TXT, which GEMDOS does not match.
  np_len = strlen(name_pattern);
  if (np_len >= 3 && name_pattern[np_len - 1] == '*' &&
      name_pattern[np_len - 2] == '.' &&
      memchr(name_pattern, '*', np_len - 2) == NULL) {
    name_pattern[np_len - 2] = '*';
    name_pattern[np_len - 1] = '\0';
    return np_len - 2;
  }
  return 0;
}

// Whether a match of a "NAME*" search has a name part other than NAME's
// length, so is not a match of the "NAME.*" GEMDOS was asked for.
static bool __not_in_flash_func(nameBeyondStem)(const DTANode *node,
                                                const FILINFO *fno) {
  if (node == NULL || node->stemLen == 0) return false;
  const char *name = fno->altname[0] ? fno->altname : fno->fname;
  return strcspn(name, ".") != node->stemLen;
}

static void __not_in_flash_func(remove_trailing_spaces)(char *str) {
  int len = strlen(str);

  // Start from the end of the string and move backwards
  while (len > 0 && str[len - 1] == ' ') {
    len--;
  }

  // Null-terminate the string at the new length
  str[len] = '\0';
}

static void __not_in_flash_func(populateDTA)(uintptr_t memory_address_dta,
                                             uint32_t dta_address,
                                             int16_t gemdos_err_code,
                                             FILINFO *fno) {
  nullifyDTA(memory_address_dta);
  // Search the folder for the files
  DTANode *dataNode = lookupDTA(dta_address);
  DTA *data = dataNode != NULL ? &dataNode->data : NULL;
  if (data != NULL) {
    if (fno) {
      memcpy(data->d_fname, fno->altname, 13);
      data->d_fname[13] = '\0';  // Ensure null-termination
      data->d_offset_drive = driveNum;
      data->d_attrib = sdcard_attribsFAT2ST(fno->fattrib);
      data->d_time = fno->ftime;
      data->d_date = fno->fdate;
      data->d_length = (uint32_t)fno->fsize;

      WRITE_AND_SWAP_LONGWORD(
          memory_address_dta,
          GEMDRIVE_DTA_TRANSFER + GEMDRIVE_DTA_MAGIC_OFFSET,
          GEMDRIVE_DTA_MAGIC);
      WRITE_AND_SWAP_LONGWORD(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 12,
                              data->d_offset_drive);
      WRITE_BYTE(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 20, data->d_attrib);
      WRITE_WORD(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 22, data->d_time);
      WRITE_WORD(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 24, data->d_date);

      WRITE_WORD(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 28,
                 data->d_length & 0xFFFF);  // Least significant 16 bits
      WRITE_WORD(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 26,
                 (data->d_length >> 16) & 0xFFFF);  // Most significant 16 bits

      memcpy((void *)(memory_address_dta + GEMDRIVE_DTA_TRANSFER + 30),
             (const void *)data->d_fname, 14);
      CHANGE_ENDIANESS_BLOCK16(memory_address_dta + GEMDRIVE_DTA_TRANSFER + 30,
                               14);
      char attribsStr[7] = "";
      sdcard_getAttribsSTStr(
          attribsStr, READ_BYTE(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 20));
      DPRINTF(
          "Populate DTA. addr: %x - attrib: %s - time: %d - date: %d - length: "
          "%x - filename: %s\n",
          dta_address, attribsStr,
          READ_WORD(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 22),
          READ_WORD(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 24),
          (uint32_t)(READ_WORD(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 26)
                     << 16) |
              (READ_WORD(memory_address_dta, GEMDRIVE_DTA_TRANSFER + 28)),
          (char *)(memory_address_dta + GEMDRIVE_DTA_TRANSFER + 30));
      WRITE_WORD(memory_address_dta, GEMDRIVE_DTA_F_FOUND, GEMDOS_EOK);
    } else {
      // If no more files found, return ENMFIL for Fsnext
      // If no files found, return EFILNF for Fsfirst
      DPRINTF("DTA at %x showing error code: %x\n", dta_address,
              gemdos_err_code);
      WRITE_WORD(memory_address_dta, GEMDRIVE_DTA_F_FOUND,
                 (uint16_t)gemdos_err_code);
      // release the memory allocated for the hash table
      releaseDTA(dta_address);
      DPRINTF("DTA at %x released. DTA table elements: %d\n", dta_address,
              countDTA());
      if (gemdos_err_code == GEMDOS_EFILNF) {
        DPRINTF("Files not found in FSFIRST.\n");
      } else {
        DPRINTF("No more files found in FSNEXT.\n");
      }
    }
  } else {
    // A search we do not know: it ended and its node is gone, so it has no
    // more files. The ST keeps the caller's DTA as it is.
    DPRINTF("DTA not found at %x\n", dta_address);
    WRITE_WORD(memory_address_dta, GEMDRIVE_DTA_F_FOUND,
               (uint16_t)GEMDOS_ENMFIL);
  }
}

static void __not_in_flash_func(addFile)(FileDescriptors **head,
                                         FileDescriptors *newFDescriptor,
                                         const char *fpath, FIL fobject,
                                         uint16_t new_fd, uint32_t owner) {
  strncpy(newFDescriptor->fpath, fpath, sizeof(newFDescriptor->fpath) - 1);
  newFDescriptor->fpath[sizeof(newFDescriptor->fpath) - 1] =
      '\0';  // Ensure null-termination
  newFDescriptor->fobject = fobject;
  newFDescriptor->fd = new_fd;
  newFDescriptor->owner = owner;
  newFDescriptor->offset = 0;
  newFDescriptor->seek_dirty = false;
  newFDescriptor->last_write_seq = 0;
  newFDescriptor->last_write_bytes = 0;
  newFDescriptor->next = *head;
  *head = newFDescriptor;
  DPRINTF("File %s added with fd %i, owner %x\n", fpath, new_fd, owner);
}

static inline FRESULT __not_in_flash_func(syncFileOffsetIfNeeded)(
    FileDescriptors *file) {
  if ((file == NULL) || !file->seek_dirty) {
    return FR_OK;
  }

  FRESULT res = f_lseek(&file->fobject, file->offset);
  if (res == FR_OK) {
    file->seek_dirty = false;
  }

  return res;
}

static void __not_in_flash_func(printFDs)(FileDescriptors *head) {
  for (const FileDescriptors *cur = head; cur; cur = cur->next) {
    DPRINTF("File descriptor: %u - Path: %s (owner %x)\n", cur->fd, cur->fpath,
            cur->owner);
  }
}

static FileDescriptors *__not_in_flash_func(getFileByPath)(
    FileDescriptors *head, const char *fpath) {
  while (head) {
    if (strcmp(head->fpath, fpath) == 0) return head;
    head = head->next;
  }
  return NULL;
}

static FileDescriptors *__not_in_flash_func(getFileByFD)(FileDescriptors *head,
                                                         uint16_t fd) {
  while (head) {
    DPRINTF("Comparing %i with %i\n", head->fd, fd);
    if (head->fd == fd) {
      DPRINTF("File descriptor found. Returning %i\n", head->fd);
      return head;
    }
    head = head->next;
  }
  return NULL;
}

static int __not_in_flash_func(deleteFileByFD)(FileDescriptors **head,
                                               uint16_t fd) {
  FileDescriptors *cur = *head;
  FileDescriptors *prev = NULL;

  while (cur) {
    if (cur->fd == fd) {
      // Unlink
      if (prev) {
        prev->next = cur->next;
      } else {
        *head = cur->next;
      }
      // Free the node’s memory
      free(cur);
      return 1;  // one node deleted
    }
    prev = cur;
    cur = cur->next;
  }
  return 0;  // no matching fd found
}
// Find the first available file descriptor
static uint16_t __not_in_flash_func(getFirstAvailableFD)(
    FileDescriptors *head) {
  // Find the lowest available FD >= FIRST_FILE_DESCRIPTOR, scanning unsorted
  // list.
  uint16_t candidate = FIRST_FILE_DESCRIPTOR;
  while (1) {
    int found = 0;
    for (FileDescriptors *cur = head; cur; cur = cur->next) {
      if (cur->fd == candidate) {
        found = 1;
        break;
      }
    }
    if (!found) return candidate;
    candidate++;
  }
}

// Forget every Fforce alias whose file handle is `fd` (0: all of them) or
// whose forcing process is `owner` (0: any).
static void __not_in_flash_func(unforceHandles)(uintptr_t memory, uint16_t fd,
                                                uint32_t owner) {
  for (int std = 0; std < GEMDRIVE_FORCED_COUNT; std++) {
    uint32_t offset = GEMDRIVE_FORCED + (uint32_t)std * 8u;
    uint32_t forced = READ_AND_SWAP_LONGWORD(memory, offset);
    uint32_t forcer = READ_AND_SWAP_LONGWORD(memory, offset + 4);
    if (forced == 0) continue;
    if ((fd == 0 || forced == fd) && (owner == 0 || forcer == owner)) {
      WRITE_AND_SWAP_LONGWORD(memory, offset, 0);
      WRITE_AND_SWAP_LONGWORD(memory, offset + 4, 0);
      DPRINTF("Fforce: standard handle %d released\n", std);
    }
  }
}

// Clean all file descriptorsº
static void __not_in_flash_func(cleanFileDescriptors)(FileDescriptors **head) {
  FileDescriptors *cur = *head;
  FileDescriptors *next;

  while (cur) {
    // Close the file if still open
    f_close(&cur->fobject);
    // Keep track of the next node
    next = cur->next;
    // Free this node
    free(cur);
    // Move to next
    cur = next;
  }
  // Reset head to empty list
  *head = NULL;
  DPRINTF("All file descriptors cleaned.\n");
}

// GEMDOS reads each part of a name as 8.3 - 8 characters before the dot, 3
// after it - and drops the rest: a program can ask for "dmalogo.imgg" and get
// DMALOGO.IMG (PP's Gamex Lemmings does). Cut `name` that way, in place, and
// say whether anything was dropped.
static bool __not_in_flash_func(cutGemdos83)(char *name) {
  bool cut = false;
  int room = 8;  // what is left of this part's name, then of its extension
  char *out = name;
  for (const char *in = name; *in; in++) {
    if (*in == '\\' || *in == '/') {
      room = 8;
    } else if (*in == '.') {
      room = 3;
    } else if (room == 0) {
      cut = true;
      continue;
    } else {
      room--;
    }
    *out++ = *in;
  }
  *out = '\0';
  return cut;
}

// dpathStr, hdFolder are global variables
static void __not_in_flash_func(getLocalFullPathname)(uint16_t *pyldPtr,
                                                      char *tmp_filepath) {
  // Obtain the fname string and keep it in memory
  // concatenated path and filename
  char path_filename[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
  char tmp_path[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};

  COPY_AND_CHANGE_ENDIANESS_BLOCK16(pyldPtr, path_filename,
                                    GEMDRIVE_MAX_FOLDER_LENGTH);
  DPRINTF("dpathStr: %s\n", dpathStr);
  DPRINTF("path_filename: %s\n", path_filename);
  if (path_filename[1] == ':') {
    // If the path has the drive letter, jump two positions
    // and ignore the dpathStr
    snprintf(path_filename, GEMDRIVE_MAX_FOLDER_LENGTH, "%s",
             path_filename + 2);
    DPRINTF("New path_filename: %s\n", path_filename);
    snprintf(tmp_path, GEMDRIVE_MAX_FOLDER_LENGTH, "%s/", hdFolder);
  } else if (path_filename[0] == '\\') {
    // If the path filename has a backslash, ignore the dpathStr
    DPRINTF("New path_filename: %s\n", path_filename);
    snprintf(tmp_path, GEMDRIVE_MAX_FOLDER_LENGTH, "%s/", hdFolder);
  } else {
    // If the path filename does not have a drive letter,
    // concatenate the path with the hdFolder and the filename
    // If the path has the drive letter, jump two positions
    if (dpathStr[1] == ':') {
      snprintf(tmp_path, GEMDRIVE_MAX_FOLDER_LENGTH, "%s/%s", hdFolder,
               dpathStr + 2);
    } else {
      snprintf(tmp_path, GEMDRIVE_MAX_FOLDER_LENGTH, "%s/%s", hdFolder,
               dpathStr);
    }
  }
  snprintf(tmp_filepath, GEMDRIVE_MAX_FOLDER_LENGTH, "%s/%s", tmp_path,
           path_filename);
  sdcard_back2ForwardSlash(tmp_filepath);

  // Remove duplicated forward slashes
  sdcard_removeDupSlashes(tmp_filepath);

  // A name only TOS's 8.3 reading finds: when the name as it came is not on
  // the card and its 8.3 form is, use that, as GEMDOS would. Only the
  // program's part is cut, never the card's folder or the current path.
  char cut_filepath[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
  int cut_from = snprintf(cut_filepath, GEMDRIVE_MAX_FOLDER_LENGTH, "%s/",
                          tmp_path);
  if (cut_from > 0 && cut_from < GEMDRIVE_MAX_FOLDER_LENGTH) {
    snprintf(cut_filepath + cut_from, GEMDRIVE_MAX_FOLDER_LENGTH - cut_from,
             "%s", path_filename);
    if (cutGemdos83(cut_filepath + cut_from)) {
      sdcard_back2ForwardSlash(cut_filepath);
      sdcard_removeDupSlashes(cut_filepath);
      if (f_stat(tmp_filepath, NULL) != FR_OK &&
          f_stat(cut_filepath, NULL) == FR_OK) {
        DPRINTF("Not on the card: %s. As 8.3: %s\n", tmp_filepath,
                cut_filepath);
        strcpy(tmp_filepath, cut_filepath);
      }
    }
  }
}

static void printVars(uint32_t mem) {
  // DPRINTF("Printing shared variables\n");
  DPRINTF(" GEMDRIVE_REENTRY_TRAP(0x%04x): %x\n", GEMDRIVE_REENTRY_TRAP,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_REENTRY_TRAP)));
  // For strings, swapping is not applicable, so print as is.
  DPRINTF(" GEMDRIVE_DEFAULT_PATH(0x%04x): %s\n", GEMDRIVE_DEFAULT_PATH,
          (char *)(mem + GEMDRIVE_DEFAULT_PATH));
  DPRINTF(" GEMDRIVE_DTA_F_FOUND(0x%04x): %x\n", GEMDRIVE_DTA_F_FOUND,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_DTA_F_FOUND)));
  DPRINTF(" GEMDRIVE_DTA_TRANSFER(0x%04x): %x\n", GEMDRIVE_DTA_TRANSFER,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_DTA_TRANSFER)));
  DPRINTF(" GEMDRIVE_DTA_EXIST(0x%04x): %x\n", GEMDRIVE_DTA_EXIST,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_DTA_EXIST)));
  DPRINTF(" GEMDRIVE_DTA_RELEASE(0x%04x): %x\n", GEMDRIVE_DTA_RELEASE,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_DTA_RELEASE)));
  DPRINTF(
      " GEMDRIVE_SET_DPATH_STATUS(0x%04x): %x\n", GEMDRIVE_SET_DPATH_STATUS,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_SET_DPATH_STATUS)));
  DPRINTF(" GEMDRIVE_FOPEN_HANDLE(0x%04x): %x\n", GEMDRIVE_FOPEN_HANDLE,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FOPEN_HANDLE)));
  DPRINTF(" GEMDRIVE_READ_BYTES(0x%04x): %x\n", GEMDRIVE_READ_BYTES,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_READ_BYTES)));
  DPRINTF(" GEMDRIVE_READ_BUFF(0x%04x): %x\n", GEMDRIVE_READ_BUFF,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_READ_BUFF)));
  DPRINTF(" GEMDRIVE_WRITE_BYTES(0x%04x): %x\n", GEMDRIVE_WRITE_BYTES,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_WRITE_BYTES)));
  DPRINTF(" GEMDRIVE_WRITE_CHK(0x%04x): %x\n", GEMDRIVE_WRITE_CHK,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_WRITE_CHK)));
  DPRINTF(" GEMDRIVE_WRITE_CONFIRM_STATUS(0x%04x): %x\n",
          GEMDRIVE_WRITE_CONFIRM_STATUS,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_WRITE_CONFIRM_STATUS)));
  DPRINTF(
      " GEMDRIVE_FCLOSE_STATUS(0x%04x): %x\n", GEMDRIVE_FCLOSE_STATUS,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FCLOSE_STATUS)));
  DPRINTF(
      " GEMDRIVE_DCREATE_STATUS(0x%04x): %x\n", GEMDRIVE_DCREATE_STATUS,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_DCREATE_STATUS)));
  DPRINTF(
      " GEMDRIVE_DDELETE_STATUS(0x%04x): %x\n", GEMDRIVE_DDELETE_STATUS,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_DDELETE_STATUS)));
  DPRINTF(
      " GEMDRIVE_FCREATE_HANDLE(0x%04x): %x\n", GEMDRIVE_FCREATE_HANDLE,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FCREATE_HANDLE)));
  DPRINTF(
      " GEMDRIVE_FDELETE_STATUS(0x%04x): %x\n", GEMDRIVE_FDELETE_STATUS,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FDELETE_STATUS)));
  DPRINTF(" GEMDRIVE_FSEEK_STATUS(0x%04x): %x\n", GEMDRIVE_FSEEK_STATUS,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FSEEK_STATUS)));
  DPRINTF(
      " GEMDRIVE_FATTRIB_STATUS(0x%04x): %x\n", GEMDRIVE_FATTRIB_STATUS,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FATTRIB_STATUS)));
  DPRINTF(
      " GEMDRIVE_FRENAME_STATUS(0x%04x): %x\n", GEMDRIVE_FRENAME_STATUS,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FRENAME_STATUS)));
  DPRINTF(
      " GEMDRIVE_FDATETIME_DATE(0x%04x): %x\n", GEMDRIVE_FDATETIME_DATE,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FDATETIME_DATE)));
  DPRINTF(
      " GEMDRIVE_FDATETIME_TIME(0x%04x): %x\n", GEMDRIVE_FDATETIME_TIME,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FDATETIME_TIME)));
  DPRINTF(
      " GEMDRIVE_FDATETIME_STATUS(0x%04x): %x\n", GEMDRIVE_FDATETIME_STATUS,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_FDATETIME_STATUS)));
  DPRINTF(" GEMDRIVE_DFREE_STATUS(0x%04x): %x\n", GEMDRIVE_DFREE_STATUS,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_DFREE_STATUS)));
  DPRINTF(" GEMDRIVE_DFREE_STRUCT(0x%04x): %x\n", GEMDRIVE_DFREE_STRUCT,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_DFREE_STRUCT)));
  DPRINTF(" GEMDRIVE_PEXEC_MODE(0x%04x): %x\n", GEMDRIVE_PEXEC_MODE,
          SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_PEXEC_MODE)));
  DPRINTF(
      " GEMDRIVE_PEXEC_STACK_ADDR(0x%04x): %x\n", GEMDRIVE_PEXEC_STACK_ADDR,
      SWAP_LONGWORD(READ_LONGWORD(mem, GEMDRIVE_PEXEC_STACK_ADDR)));
  // For strings, swapping is not applicable, so print as is.
  DPRINTF(" GEMDRIVE_PEXEC_FNAME(0x%04x): %s\n", GEMDRIVE_PEXEC_FNAME,
          (char *)(mem + GEMDRIVE_PEXEC_FNAME));
  DPRINTF(" GEMDRIVE_PEXEC_CMDLINE(0x%04x): %s\n", GEMDRIVE_PEXEC_CMDLINE,
          (char *)(mem + GEMDRIVE_PEXEC_CMDLINE));
  DPRINTF(" GEMDRIVE_PEXEC_ENVSTR(0x%04x): %s\n", GEMDRIVE_PEXEC_ENVSTR,
          (char *)(mem + GEMDRIVE_PEXEC_ENVSTR));
}

static void printPayload(uint8_t *payloadShowBytesPtr) {
  if (!payloadShowBytesPtr) return;
  const int bytesPerLine = 8;
  char ascii[bytesPerLine + 1];
  // Display the first 256 bytes: 8 bytes per line with ASCII
  for (int i = 0; i < 256; i += bytesPerLine) {
    for (int j = 0; j < bytesPerLine; ++j) {
      uint8_t c = payloadShowBytesPtr[i + j];
      ascii[j] = (c >= 32 && c <= 126) ? c : '.';
    }
    ascii[bytesPerLine] = '\0';
    DPRINTF("%04x - %02x %02x %02x %02x %02x %02x %02x %02x | %s\n", i,
            payloadShowBytesPtr[i + 0], payloadShowBytesPtr[i + 1],
            payloadShowBytesPtr[i + 2], payloadShowBytesPtr[i + 3],
            payloadShowBytesPtr[i + 4], payloadShowBytesPtr[i + 5],
            payloadShowBytesPtr[i + 6], payloadShowBytesPtr[i + 7], ascii);
  }
}

#define NUM_SHARED_VARS 4096
static uintptr_t memorySharedAddress = 0;
static uintptr_t memoryRandomTokenAddress = 0;
static uintptr_t memoryRandomTokenSeedAddress = 0;
static uintptr_t memoryFirmwareCode = 0;

// Write-chunk sequence served to the ST at GEMDRIVE_WRITE_CHK. The ST reads
// it once per Fwrite chunk and echoes it in d4 of the write command, so every
// retry of a chunk carries the number of its first attempt and no two
// distinct chunks ever share one. Bumped only when a chunk is accepted.
// Starts at 1: 0 means "no chunk accepted yet" in the per-fd memo.
static uint32_t writeChunkSeq = 1;
// Set by GEMDRVEMUL_RESTART_CALL; the main loop restarts the device once the
// Atari has its answer.
static volatile bool restartRequested = false;

bool gemdrive_restartRequested(void) { return restartRequested; }

// GEMDOS code for a FatFs failure, when the failure is about resources rather
// than the file: running out of lock entries or of heap says nothing about
// whether the file or path exists, and reporting "file not found" or "access
// denied" for it made the desktop show an empty folder or claim the disk was
// full. Anything else gets the caller's own code.
static int16_t gemdosResourceError(FRESULT fr, int16_t otherwise) {
  switch (fr) {
    case FR_TOO_MANY_OPEN_FILES:
      return GEMDOS_ENHNDL;
    case FR_NOT_ENOUGH_CORE:
      return GEMDOS_ENSMEM;
    default:
      return otherwise;
  }
}

#if defined(_DEBUG) && (_DEBUG != 0)
// Debug-only fault injection (`swd.py app gemdrive_stall`): stall after
// committing a write chunk so the ST's synchronous wait times out and it
// re-sends that chunk. That is the exact shape of the failure the chunk dedup
// guards against: the write happened, only the answer was lost. There is no
// runtime watchdog in this firmware, so a plain sleep is safe.
static volatile uint16_t gemdriveWriteStallChunks = 0;
static volatile uint16_t gemdriveWriteStallDs = 20;  // 100 ms units

void gemdrive_setWriteStall(uint16_t chunks, uint16_t deciseconds) {
  gemdriveWriteStallChunks = chunks;
  if (deciseconds > 0) {
    gemdriveWriteStallDs = deciseconds;
  }
}

// Debug-only fault injection (`swd.py app gemdrive_fail_write`): the next N
// write chunks fail as if the SD card had returned an error, through the same
// path a real failure takes, so the ST's handling of a failed write can be
// exercised without a faulty card.
static volatile uint16_t gemdriveWriteFailChunks = 0;

void gemdrive_setWriteFail(uint16_t chunks) { gemdriveWriteFailChunks = chunks; }

static bool gemdrive_failWriteIfRequested(void) {
  if (gemdriveWriteFailChunks == 0) {
    return false;
  }
  gemdriveWriteFailChunks--;
  DPRINTF("GEMDRIVE Fwrite: failing this chunk on purpose\n");
  return true;
}

static void gemdrive_stallIfRequested(void) {
  if (gemdriveWriteStallChunks == 0) {
    return;
  }
  gemdriveWriteStallChunks--;
  DPRINTF("GEMDRIVE Fwrite: stalling this answer on purpose\n");
  for (uint16_t i = 0; i < gemdriveWriteStallDs; i++) {
    sleep_ms(100);
  }
}
#endif

static void initVariables(uintptr_t mem) {
  const uint16_t numSharedVars = (0x10000 - GEMDRIVE_RANDOM_TOKEN_OFFSET) / 4;
  DPRINTF("Initializing shared variables\n");
  for (uint32_t i = 0; i < numSharedVars; i++) {
    WRITE_LONGWORD_RAW(mem, i * 4, 0);
  }
}
void __not_in_flash_func(gemdrive_init)() {
  FRESULT fr; /* FatFs function common result code */

  srand(time(0));
  DPRINTF("Initializing GEMDRIVE...\n");  // Print alwayse

  dpathStr[0] = '\\';  // Set the root folder as default
  dpathStr[1] = '\0';

  memorySharedAddress = (uintptr_t)&__rom_in_ram_start__;
  if ((memorySharedAddress & 0x3u) != 0u) {
    DPRINTF("ERROR: GEMDRIVE shared memory base 0x%08lx is not 4-byte aligned\n",
            (unsigned long)memorySharedAddress);
    assert((memorySharedAddress & 0x3u) == 0u);
    return;
  }
  memoryRandomTokenAddress = memorySharedAddress + GEMDRIVE_RANDOM_TOKEN_OFFSET;
  memoryRandomTokenSeedAddress =
      memorySharedAddress + GEMDRIVE_RANDOM_TOKEN_SEED_OFFSET;

  memoryFirmwareCode = memorySharedAddress;

  initVariables(memorySharedAddress + GEMDRIVE_RANDOM_TOKEN_OFFSET);

  // Serve the current write-chunk sequence to the ST; initVariables() just
  // zeroed the slot and the ST must never read 0 (0 = "no chunk yet" in the
  // per-descriptor memo). Keep the running value across re-inits.
  WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_WRITE_CHK,
                          writeChunkSeq);

  SettingsConfigEntry *gemDriveLetter = settings_find_entry(
      aconfig_getContext(), ACONFIG_PARAM_DRIVES_GEMDRIVE_DRIVE);
  drive = 'C';
  if (gemDriveLetter != NULL) {
    drive = gemDriveLetter->value[0];
  }
  driveNum =
      (uint8_t)toupper(drive) - 65;  // Convert the drive letter to a number.
                                     // Add 1 because 0 is the current drive
  DPRINTF("Drive letter: %c, Drive number: %u\n", drive, driveNum);

  // Mount drive. For testing purposes.
  fr = f_mount(&filesys, "0:", 1);
  bool sdMounted = (fr == FR_OK);
  DPRINTF("SD card mounted: %s\n", sdMounted ? "OK" : "Failed");

  // Read the GEMDRIVE folder from the settings
  SettingsConfigEntry *gemDriveFolder = settings_find_entry(
      aconfig_getContext(), ACONFIG_PARAM_DRIVES_GEMDRIVE_FOLDER);
  if (gemDriveFolder != NULL) {
    strncpy(hdFolder, gemDriveFolder->value, sizeof(hdFolder) - 1);
    hdFolder[sizeof(hdFolder) - 1] = '\0';  // Ensure null-termination
    DPRINTF("GEMDRIVE folder: %s\n", hdFolder);
  } else {
    DPRINTF("GEMDRIVE folder not found. Using default.\n");
    strncpy(hdFolder, "/hd", sizeof(hdFolder) - 1);
    hdFolder[sizeof(hdFolder) - 1] = '\0';  // Ensure null-termination
  }
  initializeDTAHashTable();
  DPRINTF("DTA table elements: %d\n", countDTA());
  dpathStr[0] = '\\';  // Set the root folder as default
  dpathStr[1] = '\0';

  // Enabled?
  bool gemDriveEnabled = false;
  SettingsConfigEntry *gemDriveEnabledParam = settings_find_entry(
      aconfig_getContext(), ACONFIG_PARAM_DRIVES_GEMDRIVE_ENABLED);
  if (gemDriveEnabledParam != NULL) {
    if (isTrue(gemDriveEnabledParam->value)) {
      gemDriveEnabled = true;
      DPRINTF("GEMDRIVE enabled.\n");
    } else {
      gemDriveEnabled = false;
      DPRINTF("GEMDRIVE disabled.\n");
    }
  } else {
    DPRINTF("GEMDRIVE enabled setting not found. Defaulting to disabled.\n");
    return;
  }

  uint16_t buffType = 0;  // 0: Diskbuffer, 1: Stack

  // Outside the firmware image the window is not initialized.
  unforceHandles(memorySharedAddress, 0, 0);

  SET_SHARED_VAR(GEMDRIVE_SHARED_VARIABLE_FIRST_FILE_DESCRIPTOR,
                 FIRST_FILE_DESCRIPTOR, memorySharedAddress,
                 GEMDRIVE_SHARED_VARIABLES_OFFSET);
  SET_SHARED_VAR(GEMDRIVE_SHARED_VARIABLE_DRIVE_LETTER, drive,
                 memorySharedAddress, GEMDRIVE_SHARED_VARIABLES_OFFSET);
  SET_SHARED_VAR(GEMDRIVE_SHARED_VARIABLE_DRIVE_NUMBER, driveNum,
                 memorySharedAddress, GEMDRIVE_SHARED_VARIABLES_OFFSET);
  SET_SHARED_VAR(GEMDRIVE_BUFFER_TYPE, buffType, memorySharedAddress,
                 GEMDRIVE_SHARED_VARIABLES_OFFSET);
  SET_SHARED_VAR(GEMDRIVE_SHARED_VARIABLE_ENABLED,
                 gemDriveEnabled ? 0xFFFFFFFF : 0, memorySharedAddress,
                 GEMDRIVE_SHARED_VARIABLES_OFFSET);

  if (memoryRandomTokenAddress != 0) {
    uint32_t randomToken = 0;
    DPRINTF("Init random token: %08X\n", randomToken);
    // Set the random token in the shared memory
    TPROTO_SET_RANDOM_TOKEN(memoryRandomTokenAddress, randomToken);
    // Init the random token seed in the shared memory for the next command
    uint32_t newRandomSeedToken = get_rand_32();
    DPRINTF("Set the new random token seed: %08X\n", newRandomSeedToken);
    TPROTO_SET_RANDOM_TOKEN(memoryRandomTokenSeedAddress, newRandomSeedToken);
  }

  DPRINTF("GEMDRIVE initialized with Drive Letter: %c, Drive Number: %u\n",
          drive, driveNum);
  DPRINTF("Waiting for commands...\n");
}

// Invoke this function to process the commands from the active loop in the
// main function
void __not_in_flash_func(gemdrive_loop)(TransmissionProtocol *lastProtocol,
                                        uint16_t *payloadPtr) {
  // #if defined(_DEBUG) && (_DEBUG != 0)
  //     uint16_t *ptr = ((uint16_t *)(lastProtocol).payload);

  //     // Jump the random token
  //     TPROTO_NEXT32_PAYLOAD_PTR(ptr);

  //     // Read the payload parameters
  //     uint16_t payloadSizeTmp = 4;
  //     if ((lastProtocol.payload_size > payloadSizeTmp) &&
  //         (lastProtocol.payload_size <= GEMDRIVE_PARAMETERS_MAX_SIZE)) {
  //       DPRINTF("Payload D3: 0x%04X\n", TPROTO_GET_PAYLOAD_PARAM32(ptr));
  //       TPROTO_NEXT32_PAYLOAD_PTR(ptr);
  //     }
  //     payloadSizeTmp += 4;
  //     if ((lastProtocol.payload_size > payloadSizeTmp) &&
  //         (lastProtocol.payload_size <= GEMDRIVE_PARAMETERS_MAX_SIZE)) {
  //       DPRINTF("Payload D4: 0x%04X\n", TPROTO_GET_PAYLOAD_PARAM32(ptr));
  //       TPROTO_NEXT32_PAYLOAD_PTR(ptr);
  //     }
  //     payloadSizeTmp += 4;
  //     if ((lastProtocol.payload_size > payloadSizeTmp) &&
  //         (lastProtocol.payload_size <= GEMDRIVE_PARAMETERS_MAX_SIZE)) {
  //       DPRINTF("Payload D5: 0x%04X\n", TPROTO_GET_PAYLOAD_PARAM32(ptr));
  //       TPROTO_NEXT32_PAYLOAD_PTR(ptr);
  //     }
  //     payloadSizeTmp += 4;
  //     if ((lastProtocol.payload_size > payloadSizeTmp) &&
  //         (lastProtocol.payload_size <= GEMDRIVE_PARAMETERS_MAX_SIZE)) {
  //       DPRINTF("Payload D6: 0x%04X\n", TPROTO_GET_PAYLOAD_PARAM32(ptr));
  //       TPROTO_NEXT32_PAYLOAD_PTR(ptr);
  //     }
  // #endif

  // Only check the GEMDRVEMUL commands
  if (((lastProtocol->command_id >> 8) & 0xFF) != APP_GEMDRVEMUL) return;

  // Handle the command
  switch (lastProtocol->command_id) {
    case GEMDRVEMUL_DEBUG: {
      uint32_t d3 = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);  // Read d3
      DPRINTF("DEBUG D3: %x\n", d3);
      uint32_t d4 = TPROTO_GET_NEXT32_PAYLOAD_PARAM32(
          payloadPtr);  // Move pointer and read d4
      DPRINTF("DEBUG D4: %x\n", d4);
      uint32_t d5 = TPROTO_GET_NEXT32_PAYLOAD_PARAM32(
          payloadPtr);  // Move pointer and read d5
      DPRINTF("DEBUG D5: %x\n", d5);
      if (lastProtocol->payload_size <= 20) {
        uint32_t d6 = TPROTO_GET_NEXT32_PAYLOAD_PARAM32(
            payloadPtr);  // Move pointer and read d6
        DPRINTF("DEBUG D6: %x\n", d6);
      } else {
        TPROTO_NEXT32_PAYLOAD_PTR(
            payloadPtr);  // Move pointer to payload buffer
        uint8_t *payloadShowBytesPtr = (uint8_t *)payloadPtr;
        printPayload(payloadShowBytesPtr);
      }
      break;
    }
    case GEMDRVEMUL_RESET: {
      DPRINTF("Resetting GEMDRIVE\n");
      // Reset the shared variables
      cleanDTAHashTable();
      cleanFileDescriptors(&fdescriptors);
      unforceHandles(memorySharedAddress, 0, 0);
      // The current folder of the emulated drive is ours, and it outlives an
      // Atari reset: without this a boot would resolve relative names against
      // wherever the last session happened to be. TOS starts every drive at
      // its root.
      dpathStr[0] = '\\';
      dpathStr[1] = '\0';
      // Set the continue to continue booting
      SEND_COMMAND_TO_DISPLAY(DISPLAY_COMMAND_START);
      break;
    }
    case GEMDRVEMUL_SAVE_VECTORS: {
      DPRINTF("Saving vectors\n");
      uint32_t gemdos_trap_address_old = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);
      uint32_t gemdos_trap_address_xbra =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);
      // Save the vectors needed for the floppy emulation
      DPRINTF("gemdos_trap_addres_xbra: %x\n", gemdos_trap_address_xbra);
      DPRINTF("gemdos_trap_address_old: %x\n", gemdos_trap_address_old);
      // DPRINTF("random token: %x\n", random_token);
      // Self modifying code to create the old and venerable XBRA structure
      uint32_t xbra_addr_offset = gemdos_trap_address_xbra & 0xFFFF;
      WRITE_AND_SWAP_LONGWORD(memoryFirmwareCode, xbra_addr_offset,
                              gemdos_trap_address_old);

      break;
    }
    case GEMDRVEMUL_SHOW_VECTOR_CALL: {
      uint16_t trapCall = TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);
      // Check if the call is blacklisted
      bool isBlacklisted = false;
      for (int i = 0; i < sizeof(BLACKLISTED_GEMDOS_CALLS); i++) {
        if (trapCall == BLACKLISTED_GEMDOS_CALLS[i]) {
          isBlacklisted = true;  // Found the call in the blacklist
          break;
        }
      }
      // if (!isBlacklisted)
      // {
      // If the call is not blacklisted, print its information
      DPRINTF("GEMDOS CALL: %s (%x)\n", GEMDOS_CALLS[trapCall], trapCall);
      // }
      break;
    }
    case GEMDRVEMUL_SET_SHARED_VAR: {
      uint32_t sharedVarIdx = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);
      uint32_t sharedVarValue = TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);
      SET_SHARED_VAR(sharedVarIdx, sharedVarValue, memorySharedAddress,
                     GEMDRIVE_SHARED_VARIABLES_OFFSET);
      break;
    }
    case GEMDRVEMUL_DGETDRV_CALL: {
      // Get the drive letter
      uint16_t dgetdriveVal = TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);
      DPRINTF("Dgetdrive value: %x\n", dgetdriveVal);
      break;
    }
    case GEMDRVEMUL_RESTART_CALL: {
      // The Atari asks the device to restart, so it comes back in the setup
      // menu with the card on USB. The restart itself happens in the main
      // loop: the answer to this command has to reach the Atari first.
      DPRINTF("Restart asked for from the Atari\n");
      restartRequested = true;
      break;
    }
    case GEMDRVEMUL_REENTRY_LOCK: {
      WRITE_WORD(memorySharedAddress, GEMDRIVE_REENTRY_TRAP, 0xFFFF);
      break;
    }
    case GEMDRVEMUL_REENTRY_UNLOCK: {
      WRITE_WORD(memorySharedAddress, GEMDRIVE_REENTRY_TRAP, 0);
      break;
    }
    case GEMDRVEMUL_DFREE_CALL: {
      uint16_t dfreeUnit = TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);
      DPRINTF("DFREE unit: %x. (0=Default, 1=A, 2=B, 3=C, etc...)\n",
              dfreeUnit);
      DPRINTF("Current drive: %c. Unit number: %u\n", drive, driveNum);
      // Check the free space
      DWORD freeClusters;
      FATFS *fs;
      FRESULT fr;
      // Get free space
      fr = f_getfree(hdFolder, &freeClusters, &fs);
      if (fr != FR_OK) {
        WRITE_LONGWORD_RAW(memorySharedAddress, GEMDRIVE_DFREE_STATUS,
                           GEMDOS_ERROR);
      } else {
        // TOS and the desktop compute bytes as b_free * b_clsize * b_secsize
        // in 32-bit longs, so anything past 2 GiB - 1 wraps around (a 32 GB
        // card showed ~720 MB: the free space modulo 4 GiB). Clamp the
        // reported cluster counts so the ST-side product stays within a
        // signed 32-bit value, as HDDRIVER, ACSI2STM and Hatari's GEMDOS
        // drive do. Only the report is capped; the card's real capacity is
        // untouched.
        uint32_t bytesPerCluster = (uint32_t)fs->csize * NUM_BYTES_PER_SECTOR;
        uint32_t maxClusters = 0x7FFFFFFFu / bytesPerCluster;
        uint32_t totalClusters = fs->n_fatent - 2;
        uint32_t freeReported =
            (freeClusters > maxClusters) ? maxClusters : (uint32_t)freeClusters;
        uint32_t totalReported =
            (totalClusters > maxClusters) ? maxClusters : totalClusters;
        DPRINTF(
            "Total clusters: %lu (reported %lu), free clusters: %lu (reported "
            "%lu), bytes per sector: %d, sectors per cluster: %d\n",
            (unsigned long)totalClusters, (unsigned long)totalReported,
            (unsigned long)freeClusters, (unsigned long)freeReported,
            NUM_BYTES_PER_SECTOR, fs->csize);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_DFREE_STRUCT,
                                freeReported);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_DFREE_STRUCT + 4,
                                totalReported);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_DFREE_STRUCT + 8,
                                NUM_BYTES_PER_SECTOR);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_DFREE_STRUCT + 12,
                                fs->csize);
        WRITE_LONGWORD_RAW(memorySharedAddress, GEMDRIVE_DFREE_STATUS,
                           GEMDOS_EOK);
      }
      break;
    }
    case GEMDRVEMUL_DGETPATH_CALL: {
      uint16_t dpathDrive = TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);

      DPRINTF("Dpath drive: %x\n", dpathDrive);
      DPRINTF("Dpath string: %s\n", dpathStr);

      char tmpPath[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      // Copy default path safely and ensure null-termination
      strncpy(tmpPath, dpathStr, sizeof(tmpPath) - 1);
      tmpPath[sizeof(tmpPath) - 1] = '\0';
      sdcard_forward2Backslash(tmpPath);

      // Log and remove trailing backslash if present
      // size_t tmpLen = strlen(tmpPath);
      // DPRINTF("Dpath backslash string: %s\n", tmpPath);
      // if (tmpLen > 0 && tmpPath[tmpLen - 1] == '\\') {
      //   tmpPath[tmpLen - 1] = '\0';
      // }

      DPRINTF("Dpath backslash string (no last backslash): %s\n", tmpPath);

      COPY_AND_CHANGE_ENDIANESS_BLOCK16(
          tmpPath, memorySharedAddress + GEMDRIVE_DEFAULT_PATH,
          GEMDRIVE_MAX_FOLDER_LENGTH);
      break;
    }
    case GEMDRVEMUL_DSETPATH_CALL: {
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d3
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d4
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d5

      // Obtain the fname string and keep it in memory
      char dpathTmp[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      COPY_AND_CHANGE_ENDIANESS_BLOCK16(payloadPtr, dpathTmp,
                                        GEMDRIVE_MAX_FOLDER_LENGTH);
      DPRINTF("Default path string: %s, size: %zu\n", dpathTmp,
              strlen(dpathTmp));
      // Check if the directory exists
      char tmpPath[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};

      // If path has drive prefix 'C:' remove it
      if (dpathTmp[0] == drive && dpathTmp[1] == ':') {
        DPRINTF("Drive letter found: %c. Removing it.\n", drive);
        // Remove the drive letter and colon
        size_t rem = strlen(dpathTmp + 2);
        memmove(dpathTmp, dpathTmp + 2, rem + 1);
      }

      DPRINTF("Dpath string: %s\n", dpathStr);
      DPRINTF("Dpath tmp: %s\n", dpathTmp);

      // Check if the path is relative or absolute
      if ((dpathTmp[0] != '\\') && (dpathTmp[0] != '/')) {
        // Concatenate the path with the existing dpathStr
        char tmpPathConcat[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
        snprintf(tmpPathConcat, sizeof(tmpPathConcat), "%s/%s", dpathStr,
                 dpathTmp);
        DPRINTF("Concatenated path: %s\n", tmpPathConcat);
        strncpy(dpathTmp, tmpPathConcat, sizeof(dpathTmp) - 1);
        dpathTmp[sizeof(dpathTmp) - 1] = '\0';
        DPRINTF("Dpath tmp: %s\n", dpathTmp);
      } else {
        DPRINTF("Do not concatenate the path\n");
      }
      sdcard_back2ForwardSlash(dpathTmp);

      // Normalize the path
      sdcard_normalizePath(dpathTmp);
      DPRINTF("Normalized path: %s\n", dpathTmp);

      // Concatenate the path with the hdFolder
      snprintf(tmpPath, sizeof(tmpPath), "%s/%s", hdFolder, dpathTmp);

      // Remove duplicated forward slashes
      sdcard_removeDupSlashes(tmpPath);
      sdcard_removeDupSlashes(dpathTmp);

      FILINFO fno;
      FRESULT res = f_stat(tmpPath, &fno);

      if ((res == FR_OK && (fno.fattrib & AM_DIR))) {
        DPRINTF("Directory exists: %s\n", tmpPath);
        // Copy dpathTmp to dpathStr
        strcpy(dpathStr, dpathTmp);
        DPRINTF("The new default path is: %s\n", dpathStr);
        WRITE_WORD(memorySharedAddress, GEMDRIVE_SET_DPATH_STATUS, GEMDOS_EOK);
      } else {
        DPRINTF("Directory does not exist: %s\n", tmpPath);
        WRITE_WORD(memorySharedAddress, GEMDRIVE_SET_DPATH_STATUS,
                   GEMDOS_EPTHNF);
      }
      break;
    }
    case GEMDRVEMUL_DCREATE_CALL: {
      // Obtain the pathname string and keep it in memory
      // concatenated with the local harddisk folder and the default path
      // (if any)
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // Skip d3, d4, d5

      char tmpPath[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      getLocalFullPathname(payloadPtr, tmpPath);
      DPRINTF("Folder to create: %s\n", tmpPath);

      // Check if the folder exists. If not, return an error
      uint16_t dcreateCode = GEMDOS_ERROR;
      // Create the folder
      FRESULT ferr = f_mkdir(tmpPath);
      if (ferr != FR_OK) {
        DPRINTF("ERROR: Could not create folder (%d)\r\n", ferr);
        dcreateCode = gemdosResourceError(
            ferr, (ferr == FR_NO_PATH) ? GEMDOS_EPTHNF : GEMDOS_EACCDN);
      } else {
        DPRINTF("Folder created\n");
        dcreateCode = GEMDOS_EOK;
      }
      WRITE_WORD(memorySharedAddress, GEMDRIVE_DCREATE_STATUS, dcreateCode);
      break;
    }
    case GEMDRVEMUL_DDELETE_CALL: {
      // Obtain the pathname string and keep it in memory
      // concatenated with the local harddisk folder and the default path
      // (if any)
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // Skip d3, d4, d5

      char tmpPath[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      getLocalFullPathname(payloadPtr, tmpPath);
      DPRINTF("Folder to delete: %s\n", tmpPath);

      // Check if the folder exists. If not, return an error
      uint16_t ddeleteCode = GEMDOS_ERROR;
      if (sdcard_dirExist(tmpPath) == 0) {
        DPRINTF("ERROR: Folder does not exist\n");
        ddeleteCode = GEMDOS_EPTHNF;
      } else {
        // Delete the folder
        FRESULT ferr = f_unlink(tmpPath);
        if (ferr != FR_OK) {
          DPRINTF("ERROR: Could not delete folder (%d)\r\n", ferr);
          if (ferr == FR_DENIED) {
            DPRINTF("ERROR: Folder is not empty\n");
            ddeleteCode = GEMDOS_EACCDN;
          } else if (ferr == FR_NO_PATH) {
            DPRINTF("ERROR: Folder does not exist\n");
            ddeleteCode = GEMDOS_EPTHNF;
          } else {
            DPRINTF("ERROR: Internal error: %d\n", ferr);
            ddeleteCode = GEMDOS_EINTRN;
          }
        } else {
          DPRINTF("Folder deleted\n");
          ddeleteCode = GEMDOS_EOK;
        }
      }
      WRITE_WORD(memorySharedAddress, GEMDRIVE_DDELETE_STATUS, ddeleteCode);
      break;
    }
    case GEMDRVEMUL_FSETDTA_CALL: {
      uint32_t ndta = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);  // d3 register
      // Just note where the caller wants its results. The table holds
      // searches, and Fsfirst is what starts one: it releases whatever is at
      // this address and inserts a fresh node. Adding a node here instead
      // logged an error every time a program pointed the DTA at an address it
      // had used before, which is what programs do, and left a node behind for
      // every address that never began a search at all.
      DPRINTF("Fsetdta at %x. Searches under way: %d\n", ndta, countDTA());
      break;
    }
    case GEMDRVEMUL_DTA_EXIST_CALL: {
      uint32_t ndta = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);  // d3 register
      DTANode *currentDTANode = lookupDTA(ndta);
      DPRINTF("DTA %x exists: %s\n", ndta, (currentDTANode) ? "TRUE" : "FALSE");
      WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_DTA_EXIST,
                              (currentDTANode ? ndta : 0));
      break;
    }
    case GEMDRVEMUL_DTA_RELEASE_CALL: {
      uint32_t ndta = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);  // d3 register
      DPRINTF("Releasing DTA: %x\n", ndta);
      DTANode *dtaNode = lookupDTA(ndta);
      if (dtaNode) {
        releaseDTA(ndta);
        DPRINTF("Existing DTA at %x released. DTA table elements: %d\n", ndta,
                countDTA());
      }
      nullifyDTA(memorySharedAddress);

      WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_DTA_RELEASE,
                              countDTA());
      break;
    }
    case GEMDRVEMUL_FSFIRST_CALL: {
      uint32_t ndta = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);  // d3 register
      uint32_t attribs = TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);  // d4
      // d5 used to carry the ST address of the file specification, which only
      // ever reached a trace: the string itself comes in the buffer. It says
      // who is searching instead, so the search can be released when that
      // process ends.
      uint32_t searchOwner =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);  // d5
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);              // Skip d6 register

      char pattern[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      char internalPath[GEMDRIVE_FATFS_MAX_FOLDER_LENGTH] = {0};
      size_t stemLen = 0;  // see nameBeyondStem()
      {
        char fspecString[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
        char tmpString[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
        char pathForwardslash[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};

        // Read the fspecSTBufAddr string swapping and changing the
        // endianness
        COPY_AND_CHANGE_ENDIANESS_BLOCK16(payloadPtr, tmpString,
                                          GEMDRIVE_MAX_FOLDER_LENGTH);
        DPRINTF("Fspec string: %s\n", tmpString);
        sdcard_back2ForwardSlash(tmpString);
        DPRINTF("Fspec string backslash: %s\n", tmpString);

        if (tmpString[1] == ':') {
          // If the path has the drive letter, jump two positions
          // and ignore the dpathStr
          snprintf(tmpString, GEMDRIVE_MAX_FOLDER_LENGTH, "%s", tmpString + 2);
          DPRINTF("New path_filename: %s\n", tmpString);
        }
        if (tmpString[0] == '/') {
          DPRINTF("Root folder found. Ignoring default path.\n");
          strcpy(fspecString, tmpString);
        } else {
          DPRINTF("Need to concatenate the default path: %s\n", dpathStr);
          snprintf(fspecString, sizeof(fspecString), "%s/%s", dpathStr,
                   tmpString);
          DPRINTF("Full fspecSTBufAddr string: %s\n", fspecString);
        }

        // Remove duplicated forward slashes
        sdcard_removeDupSlashes(fspecString);
        stemLen = searchPath2ST(fspecString, internalPath, pathForwardslash,
                                pattern);
        // Get the attributes string
        char attribsStr[7] = "";
        sdcard_getAttribsSTStr(attribsStr, attribs);

        DPRINTF("FSFIRST params ndta: %x, attribs: %s, owner: %x, fspec: %s\n",
                ndta, attribsStr, searchOwner, fspecString);
      }

      // Remove all the trailing spaces in the pattern
      remove_trailing_spaces(pattern);

      releaseDTA(ndta);  // Just in case, release the DTA if it exists
      DTANode *currentDTANode = NULL;
      DPRINTF("Setting DTA: %x\n", ndta);
      int err = insertDTA(ndta, searchOwner);
      switch (err) {
        case 0:
          DPRINTF("Fsfirst at %x. Searches under way: %d\n", ndta, countDTA());
          break;
        case -1:
          DPRINTF("ERROR: out of memory starting the search at %x\n", ndta);
          break;
        default:
          // The release above means the address cannot be taken.
          DPRINTF("ERROR: could not start the search at %x (%d)\n", ndta, err);
          break;
      }
      if (err != 0) {
        int16_t errorCode = (err == -1) ? GEMDOS_ENSMEM : GEMDOS_EINTRN;
        WRITE_WORD(memorySharedAddress, GEMDRIVE_DTA_F_FOUND, errorCode);
        nullifyDTA(memorySharedAddress);
        break;
      }

      currentDTANode = lookupDTA(ndta);
      if (currentDTANode == NULL) {
        DPRINTF("FSFIRST Error: DTA at %x was not found after insertion.\n",
                ndta);
        releaseDTA(ndta);
        WRITE_WORD(memorySharedAddress, GEMDRIVE_DTA_F_FOUND, GEMDOS_EINTRN);
        nullifyDTA(memorySharedAddress);
        break;
      }
      DPRINTF("DTA at %x added.\n", ndta);

      if (!(attribs & FS_ST_LABEL)) {
        attribs |= FS_ST_ARCH;
      }

      currentDTANode->attribs = attribs;
      currentDTANode->stemLen = (uint8_t)stemLen;

      if (currentDTANode->dj != NULL) {
        DPRINTF("DTA at %x already has a directory object. Freeing it\n", ndta);
        // Mirror dta_node_free's ordering: close the directory (releasing
        // any FatFS internal state it pinned) before freeing the DIR object.
        // Defensive — this path should not normally fire because the
        // releaseDTA() call above already cleaned any prior node.
        (void)f_closedir(currentDTANode->dj);
        free(currentDTANode->dj);
        currentDTANode->dj = NULL;
      }
      DPRINTF("Creating new directory object\n");
      currentDTANode->dj = (DIR *)malloc(sizeof(DIR));
      if (currentDTANode->dj == NULL) {
        DPRINTF("FSFIRST Error: Could not allocate directory object for %x.\n",
                ndta);
        releaseDTA(ndta);
        WRITE_WORD(memorySharedAddress, GEMDRIVE_DTA_F_FOUND, GEMDOS_ENSMEM);
        nullifyDTA(memorySharedAddress);
        break;
      }
      memset(currentDTANode->dj, 0, sizeof(DIR));

      // FILINFO is an output structure
      FILINFO fno = {0};

      size_t len = strlen(pattern) + 1;  // include terminator
      char *buf = malloc(len);           // single allocation
      if (!buf) {
        DPRINTF("FSFIRST Error: Could not allocate pattern buffer for %x.\n",
                ndta);
        free(currentDTANode->dj);
        currentDTANode->dj = NULL;
        releaseDTA(ndta);
        WRITE_WORD(memorySharedAddress, GEMDRIVE_DTA_F_FOUND, GEMDOS_ENSMEM);
        nullifyDTA(memorySharedAddress);
        break;
      } else {
        memcpy(buf, pattern, len);  // one copy
        currentDTANode->pat = buf;
        currentDTANode->dj->pat = buf;
      }

      DPRINTF("Fsfirst Full internal path: %s, filename pattern: %s[%d]\n",
              internalPath, pattern, strlen(pattern));

      // FRESULT fr = f_opendir(currentDTANode->dj, internalPath);
      FRESULT fr = f_findfirst(currentDTANode->dj, &fno, internalPath,
                               currentDTANode->pat);
      while (fr == FR_OK && fno.fname[0] != '\0' &&
             (!(attribs & sdcard_attribsFAT2ST(fno.fattrib)) ||
              ((fno.fname[0] == '.') ||
               (fno.fname[0] == '.' && fno.fname[1] == '_')) ||
              nameBeyondStem(currentDTANode, &fno))) {
        fr = f_findnext(currentDTANode->dj, &fno);
      }

      DPRINTF("Fsfirst fr: %d and filename: %s\n", fr, fno.fname);

      if (fr == FR_OK && fno.fname[0]) {
        if (fno.altname[0] == 0) {
          // Copy the fname to altname. It's already a 8.3 file format
          memcpy(fno.altname, fno.fname, sizeof(fno.altname));
        }
        uint8_t attribsConvST = sdcard_attribsFAT2ST(fno.fattrib);
        char attribsStr[7] = "";
        sdcard_getAttribsSTStr(attribsStr, attribsConvST);
        char shortenFname[14];
        char upperFilename[14];
        char filteredFilename[14];
        sdcard_filterFname(fno.altname, filteredFilename);
        sdcard_upperFname(filteredFilename, upperFilename);
        sdcard_shortenFname(upperFilename, shortenFname);

        memcpy(fno.altname, shortenFname, 13);

        // Filter out elements that do not match the attributes
        if (attribsConvST & attribs) {
          DPRINTF("Found: %s, attr: %s\n", fno.altname, attribsStr);
          populateDTA(memorySharedAddress, ndta, GEMDOS_EFILNF, &fno);
          DPRINTF("DTA at %x populated with: %s\n", ndta, fno.altname);
          DPRINTF("currentDTANode dj pat: %s\n", currentDTANode->dj->pat);
          DPRINTF("currentDTANode dj: %x\n", currentDTANode->dj);
        } else {
          DPRINTF("Skipped: %s, attr: %s\n", fno.altname, attribsStr);
          int16_t errorCode = GEMDOS_EFILNF;
          DPRINTF("DTA at %x showing error code: %x\n", ndta, errorCode);
          WRITE_WORD(memorySharedAddress, GEMDRIVE_DTA_F_FOUND, errorCode);
          if (currentDTANode) {
            releaseDTA(ndta);
            DPRINTF("Existing DTA at %x released. DTA table elements: %d\n",
                    ndta, countDTA());
            nullifyDTA(memorySharedAddress);
          }
        }
      } else {
        f_closedir(currentDTANode->dj);
        if (currentDTANode->dj != NULL) {
          free(currentDTANode->dj);
          currentDTANode->dj = NULL;
        }
        DPRINTF("Nothing returned from Fsfirst\n");
        int16_t errorCode = gemdosResourceError(
            fr, (fr == FR_NO_PATH) ? GEMDOS_EPTHNF : GEMDOS_EFILNF);
        DPRINTF("DTA at %x showing error code: %x\n", ndta, errorCode);
        if (currentDTANode) {
          releaseDTA(ndta);
          DPRINTF("Existing DTA at %x released. DTA table elements: %d\n", ndta,
                  countDTA());
        }
        WRITE_WORD(memorySharedAddress, GEMDRIVE_DTA_F_FOUND, errorCode);
        nullifyDTA(memorySharedAddress);
      }
      break;
    }
    case GEMDRVEMUL_FSNEXT_CALL: {
      uint32_t ndta = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);  // d3 register
      DPRINTF("Fsnext ndta: %x\n", ndta);

      FRESULT fr; /* Return value */
      DTANode *dtaNode = lookupDTA(ndta);

      bool ndtaExists = dtaNode ? true : false;

      DPRINTF("DTA exists: %s\n", ndtaExists ? "TRUE" : "FALSE");
      DPRINTF("DTA node: %x\n", dtaNode);
      if (dtaNode) {
        DPRINTF("DTA node pat: %s\n", dtaNode->pat);
        DPRINTF("DTA node attribs: %x\n", dtaNode->attribs);
        DPRINTF("DTA node dj: %x\n", dtaNode->dj);
      }

      if (dtaNode != NULL && dtaNode->dj != NULL && ndtaExists) {
        uint32_t attribs = dtaNode->attribs;
        if (!(attribs & FS_ST_LABEL)) {
          attribs |= FS_ST_ARCH;
        }

        // We need to filter out the elements that does not make sense in
        // the FsFat environment And in the Atari ST environment
        fr = FR_OK;
        FILINFO fno = {0};

        fr = f_findnext(dtaNode->dj, &fno);
        while (fr == FR_OK && fno.fname[0] != '\0' &&
               (!(attribs & sdcard_attribsFAT2ST(fno.fattrib)) ||
                ((fno.fname[0] == '.') ||
                 (fno.fname[0] == '.' && fno.fname[1] == '_')) ||
                nameBeyondStem(dtaNode, &fno))) {
          fr = f_findnext(dtaNode->dj, &fno);
        }

        if (fr != FR_OK) {
          DPRINTF("ERROR: Could not find next file (%d)\r\n", fr);
        }
        DPRINTF("Fsnext ndta: %x, fr: %d and filename: %s\n", ndta, fr,
                fno.fname);
        if (fr == FR_OK && fno.fname[0]) {
          if (fno.altname[0] == 0) {
            // Copy the fname to altname. It's already a 8.3 file format
            memcpy(fno.altname, fno.fname, sizeof(fno.altname));
          }
          DPRINTF("Found: %s\n", fno.altname);
          char shortenFilename[14];
          char upperFilename[14];
          char filteredFilename[14];
          sdcard_filterFname(fno.altname, filteredFilename);
          sdcard_upperFname(filteredFilename, upperFilename);
          sdcard_shortenFname(upperFilename, shortenFilename);
          memcpy(fno.altname, shortenFilename, 13);

          uint8_t attribs = fno.fattrib;
          uint8_t attribsConvST = sdcard_attribsFAT2ST(attribs);
          if (!(attribs & (FS_ST_LABEL))) {
            attribs |= FS_ST_ARCH;
          }
          char attribsStr[7] = "";
          sdcard_getAttribsSTStr(attribsStr, attribsConvST);
          DPRINTF("Found: %s, attr: %s\n", fno.altname, attribsStr);
          // Populate the DTA with the next file found
          populateDTA(memorySharedAddress, ndta, GEMDOS_ENMFIL, &fno);
        } else {
          f_closedir(dtaNode->dj);
          if (dtaNode->dj != NULL) {
            free(dtaNode->dj);
            dtaNode->dj = NULL;
          }
          DPRINTF("Nothing found\n");
          // A FatFs failure is not the end of the listing: report the
          // resource error rather than cutting the listing short silently.
          int16_t errorCode = gemdosResourceError(fr, GEMDOS_ENMFIL);
          DPRINTF("DTA at %x showing error code: %x\n", ndta, errorCode);
          WRITE_WORD(memorySharedAddress, GEMDRIVE_DTA_F_FOUND, errorCode);
          if (ndtaExists) {
            releaseDTA(ndta);
            DPRINTF("Existing DTA at %x released. DTA table elements: %d\n",
                    ndta, countDTA());
          }
          nullifyDTA(memorySharedAddress);
        }
      } else {
        // The search ended and its node is gone, or we never had one: either
        // way this DTA has no more files. The ST keeps the caller's DTA, so a
        // program that keeps calling Fsnext gets the same answer.
        DPRINTF("Fsnext on a search that is over\n");
        int16_t errorCode = GEMDOS_ENMFIL;
        DPRINTF("DTA at %x showing error code: %x\n", ndta, errorCode);
        WRITE_WORD(memorySharedAddress, GEMDRIVE_DTA_F_FOUND, errorCode);
        if (ndtaExists) {
          releaseDTA(ndta);
          DPRINTF("Existing DTA at %x released. DTAtable elements: %d\n", ndta,
                  countDTA());
        }
        nullifyDTA(memorySharedAddress);
      }
      break;
    }
    case GEMDRVEMUL_FOPEN_CALL: {
      uint16_t fopenMode = TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d3
      uint32_t fopenOwner = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d4
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d5

      char tmpFilepath[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      getLocalFullPathname(payloadPtr, tmpFilepath);
      DPRINTF("Opening file: %s with mode: %x\n", tmpFilepath, fopenMode);
      // Convert the fopenMode to FatFs mode
      DPRINTF("Fopen mode: %x\n", fopenMode);
      BYTE FatFSOpenMode = 0;
      switch (fopenMode) {
        case 0:  // Read only
          FatFSOpenMode = FA_READ;
          break;
        case 1:  // Write only
          FatFSOpenMode = FA_WRITE;
          break;
        case 2:  // Read/Write
          FatFSOpenMode = FA_READ | FA_WRITE;
          break;
        default:
          DPRINTF("ERROR: Invalid mode: %x\n", fopenMode);
          WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FOPEN_HANDLE,
                                  GEMDOS_EACCDN);
          break;
      }
      DPRINTF("FatFs open mode: %x\n", FatFSOpenMode);
      if (fopenMode <= 2) {
        // Open the file with FatFs
        FIL fobj;
        FRESULT fr = f_open(&fobj, tmpFilepath, FatFSOpenMode);
        if (fr != FR_OK) {
          DPRINTF("ERROR: Could not open file (%d)\r\n", fr);
          WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FOPEN_HANDLE,
                                  gemdosResourceError(fr, GEMDOS_EFILNF));
        } else {
          // Add the file to the list of open files
          int fdCount = getFirstAvailableFD(fdescriptors);
          DPRINTF("Opening file with new file descriptor: %d\n", fdCount);
          FileDescriptors *newFDescriptor = malloc(sizeof(FileDescriptors));
          if (newFDescriptor == NULL) {
            DPRINTF("Memory allocation failed for new FileDescriptors\n");
            DPRINTF("ERROR: Could not add file to the list of open files\n");
            FRESULT closeFr = f_close(&fobj);
            if (closeFr != FR_OK) {
              DPRINTF("ERROR: Could not close file after allocation failure (%d)\n",
                      closeFr);
            }
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FOPEN_HANDLE,
                                    GEMDOS_EINTRN);
          } else {
            addFile(&fdescriptors, newFDescriptor, tmpFilepath, fobj, fdCount,
                    fopenOwner);

            DPRINTF("File opened with file descriptor: %d\n", fdCount);
            // Return the file descriptor
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FOPEN_HANDLE,
                                    fdCount);
          }
        }
      }
      break;
    }
    case GEMDRVEMUL_FCLOSE_CALL: {
      uint16_t fcloseFD = TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);
      DPRINTF("Closing file with fd: %x\n", fcloseFD);
      // Obtain the file descriptor
      FileDescriptors *file = getFileByFD(fdescriptors, fcloseFD);
      uint16_t exitCode = GEMDOS_EOK;
      if (file == NULL) {
        DPRINTF("ERROR: File descriptor not found\n");
        exitCode = GEMDOS_EIHNDL;
      } else {
        // Close the file with FatFs
        FRESULT ferr = f_close(&file->fobject);
        if (ferr == FR_INVALID_OBJECT) {
          DPRINTF("ERROR: File descriptor is not valid\n");
          exitCode = GEMDOS_EIHNDL;
        } else if (ferr != FR_OK) {
          DPRINTF("ERROR: Could not close file (%d)\r\n", ferr);
          exitCode = GEMDOS_EINTRN;
        } else {
          // Remove the file from the list of open files
          deleteFileByFD(&fdescriptors, fcloseFD);
          unforceHandles(memorySharedAddress, fcloseFD, 0);
          DPRINTF("File closed\n");
        }
      }
      WRITE_WORD(memorySharedAddress, GEMDRIVE_FCLOSE_STATUS, exitCode);
      break;
    }
    case GEMDRVEMUL_PTERM_CALL: {
      // TOS closes every file of an ending process; close its GEMDRIVE files
      // too, or each keeps a FatFs FIL and lock entry until the next reset.
      uint32_t ptermOwner = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);
      int closed = 0;
      FileDescriptors **link = &fdescriptors;
      while (*link != NULL) {
        FileDescriptors *cur = *link;
        if (cur->owner == ptermOwner) {
          f_close(&cur->fobject);
          *link = cur->next;
          free(cur);
          closed++;
        } else {
          link = &cur->next;
        }
      }
      unforceHandles(memorySharedAddress, 0, ptermOwner);
      // A search the process walked to its end is already gone; one it
      // abandoned is not, and it holds an open directory. It ends with its
      // process, as the files do.
      int searches = releaseDTAsOfOwner(ptermOwner);
      DPRINTF("Pterm of basepage %x: %d file(s) closed, %d search(es) ended\n",
              ptermOwner, closed, searches);
      break;
    }
    case GEMDRVEMUL_FFORCE_CALL: {
      // Fforce(std, handle): make a standard handle an alias of a GEMDRIVE
      // file (handle 0: drop the alias). TOS cannot, it refuses any handle it
      // did not allocate.
      uint16_t std = TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);
      uint32_t handle = TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr) & 0xFFFFu;
      uint32_t forcer = TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);
      int32_t status = GEMDOS_EOK;
      if (std >= GEMDRIVE_FORCED_COUNT) {
        status = GEMDOS_EIHNDL;
      } else if (handle == 0) {
        uint32_t offset = GEMDRIVE_FORCED + (uint32_t)std * 8u;
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, offset, 0);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, offset + 4, 0);
        DPRINTF("Fforce: standard handle %u released\n", std);
      } else if (getFileByFD(fdescriptors, (uint16_t)handle) == NULL) {
        status = GEMDOS_EIHNDL;
      } else {
        uint32_t offset = GEMDRIVE_FORCED + (uint32_t)std * 8u;
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, offset, handle);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, offset + 4, forcer);
        DPRINTF("Fforce: standard handle %u -> %lu (basepage %lx)\n", std,
                (unsigned long)handle, (unsigned long)forcer);
      }
      WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FFORCE_STATUS,
                              (uint32_t)status);
      break;
    }

    case GEMDRVEMUL_FCREATE_CALL: {
      uint16_t fCreateMode =
          TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);  // d3 register
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);       // skip d3
      uint32_t fCreateOwner = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);       // skip d4
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);       // skip d5

      // Obtain the fname string and keep it in memory
      // concatenated path and filename
      char tmpFilepath[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      getLocalFullPathname(payloadPtr, tmpFilepath);
      DPRINTF("Creating file: %s with mode: %x\n", tmpFilepath, fCreateMode);

      // CREATE ALWAYS MODE
      BYTE fatFSCreateMode = FA_READ | FA_WRITE | FA_CREATE_ALWAYS;
      DPRINTF("FatFs create mode: %x\n", fatFSCreateMode);

      // Open the file with FatFs
      FIL fObj;
      FRESULT ferr = f_open(&fObj, tmpFilepath, fatFSCreateMode);
      uint16_t errorCode = GEMDOS_EOK;
      if (ferr != FR_OK) {
        DPRINTF("ERROR: Could not create file (%d)\r\n", ferr);
        errorCode = gemdosResourceError(ferr, GEMDOS_EPTHNF);
      } else {
        // Add the file to the list of open files
        int fdCounter = getFirstAvailableFD(fdescriptors);
        DPRINTF("File created with file descriptor: %d\n", fdCounter);
        FileDescriptors *newFDescriptor = malloc(sizeof(FileDescriptors));
        if (newFDescriptor == NULL) {
          DPRINTF("Memory allocation failed for new FileDescriptors\n");
          DPRINTF("ERROR: Could not add file to the list of open files\n");
          FRESULT closeFr = f_close(&fObj);
          if (closeFr != FR_OK) {
            DPRINTF(
                "ERROR: Could not close created file after allocation failure (%d)\n",
                closeFr);
          }
          errorCode = GEMDOS_EINTRN;
        } else {
          addFile(&fdescriptors, newFDescriptor, tmpFilepath, fObj, fdCounter,
                  fCreateOwner);

          // MISSING ATTRIBUTE MODIFICATION
          char fattrSTStr[7] = "";
          sdcard_getAttribsSTStr(fattrSTStr, fCreateMode);
          DPRINTF("New file attributes: %s\n", fattrSTStr);
          BYTE fattrFatFSNew = (BYTE)sdcard_attribsST2FAT(fCreateMode);
          ferr = f_chmod(tmpFilepath, fattrFatFSNew, AM_RDO | AM_HID | AM_SYS);
          if (ferr != FR_OK) {
            // The program gets an error and no handle, so the file must
            // not stay open behind it.
            DPRINTF("ERROR: Could not set file attributes (%d)\r\n", ferr);
            FileDescriptors *created = getFileByFD(fdescriptors, fdCounter);
            if (created != NULL) {
              f_close(&created->fobject);
              deleteFileByFD(&fdescriptors, fdCounter);
            }
            errorCode = GEMDOS_EACCDN;
          } else {
            // Return the file descriptor
            errorCode = fdCounter;
          }
        }
      }
      WRITE_WORD(memorySharedAddress, GEMDRIVE_FCREATE_HANDLE, errorCode);

      break;
    }
    case GEMDRVEMUL_FDELETE_CALL: {
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d3
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d4
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d5
      // Obtain the fname string and keep it in memory
      // concatenated path and filename
      char tmpFilePath[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      getLocalFullPathname(payloadPtr, tmpFilePath);
      int16_t status = GEMDOS_EOK;
      // Check first if the file is open. If so, cancel the operation
      FileDescriptors *file = getFileByPath(fdescriptors, tmpFilePath);
      if (file != NULL) {
        DPRINTF("File is open. Access denied. Cancelling operation\n");
        status = GEMDOS_EACCDN;
      }
      // TOS 4's GEMDOS answers a folder EACCDN and a missing folder EPTHNF,
      // where TOS 1.04 to 2.06 and EmuTOS answer EFILNF to both: GEMDRIVE
      // answers as the TOS it runs on. The ST's TOS version word is in the
      // high word of the SVERSION shared variable.
      uint32_t sversion = 0;
      GET_SHARED_VAR(GEMDRIVE_SVERSION, &sversion, memorySharedAddress,
                     GEMDRIVE_SHARED_VARIABLES_OFFSET);
      bool tos4 = (sversion >> 16) >= 0x0400;
      // f_unlink removes an empty folder too; Fdelete removes only files, as
      // TOS's does.
      FILINFO fdeleteInfo;
      if (status == GEMDOS_EOK && f_stat(tmpFilePath, &fdeleteInfo) == FR_OK &&
          (fdeleteInfo.fattrib & AM_DIR)) {
        DPRINTF("ERROR: %s is a folder\n", tmpFilePath);
        status = tos4 ? GEMDOS_EACCDN : GEMDOS_EFILNF;
      }
      // If the file was open and it was not possible to close it, return an
      // error
      if (status == GEMDOS_EOK) {
        DPRINTF("Deleting file: %s\n", tmpFilePath);
        // Delete the file
        FRESULT ferr = f_unlink(tmpFilePath);
        if (ferr != FR_OK) {
          DPRINTF("ERROR: Could not delete file (%d)\r\n", ferr);
          if (ferr == FR_DENIED) {
            DPRINTF("ERROR: Not enough permissions to delete file\n");
            status = GEMDOS_EACCDN;
          } else if (ferr == FR_NO_PATH && tos4) {
            DPRINTF("ERROR: Folder does not exist\n");
            status = GEMDOS_EPTHNF;
          } else if (ferr == FR_NO_PATH || ferr == FR_NO_FILE) {
            // TOS answers EFILNF whether the file or (before TOS 4) its folder
            // is missing.
            DPRINTF("ERROR: File does not exist\n");
            status = GEMDOS_EFILNF;
          } else {
            DPRINTF("ERROR: Internal error\n");
            status = GEMDOS_EINTRN;
          }
        } else {
          DPRINTF("File deleted\n");
          status = GEMDOS_EOK;
        }
      }
      // A word, as the ST reads it (move.w + ext.l): written as a long, the ST
      // got the sign half and every error reached the program as -1.
      WRITE_WORD(memorySharedAddress, GEMDRIVE_FDELETE_STATUS, status);
      break;
    }
    case GEMDRVEMUL_FSEEK_CALL: {
      uint16_t fd =
          TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);  // file descriptor (d3)
      int32_t off =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);  // offset (d4)
      uint16_t mode =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM16(payloadPtr);  // mode (d5)

      FileDescriptors *file = getFileByFD(fdescriptors, fd);
      if (!file) {
        DPRINTF("ERROR: FD %u not found\n", fd);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FSEEK_STATUS,
                                GEMDOS_EIHNDL);
        break;
      }

      // As TOS's xlseek: the offset is from the start, the current position
      // or the end, and a position before the start or past the end is
      // refused with ERANGE, the position left where it was. Clamping it
      // instead answered a position the program never asked for; mintlib's
      // isatty() probes every file with a seek one byte ahead.
      int64_t size = (int64_t)f_size(&file->fobject);
      int64_t newOff = 0;
      bool isValid = true;
      switch (mode) {
        case SEEK_SET:
          newOff = off;
          break;
        case SEEK_CUR:
          newOff = (int64_t)file->offset + off;
          break;
        case SEEK_END:
          newOff = size + off;
          break;
        default:
          DPRINTF("ERROR: Invalid seek mode %u\n", mode);
          WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FSEEK_STATUS,
                                  GEMDOS_EINVFN);
          isValid = false;
      }
      if (isValid && (newOff < 0 || newOff > size)) {
        DPRINTF("Seek FD %u outside the file: %ld\n", fd, (long)newOff);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FSEEK_STATUS,
                                GEMDOS_ERANGE);
        isValid = false;
      }
      if (isValid) {
        file->offset = (FSIZE_t)newOff;
        file->seek_dirty = true;
        DPRINTF("Seek FD %u, offset %x\n", fd, (FSIZE_t)newOff);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FSEEK_STATUS,
                                file->offset);
      }
      break;
    }
    case GEMDRVEMUL_FATTRIB_CALL: {
      uint16_t fattrFlag =
          TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);  // d3 register
      // Obtain the new attributes, if FATTRIB_SET is set
      uint16_t fattrNew =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM16(payloadPtr);  // d4 register
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);              // Skip d5 register
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);              // Skip d6 register

      // Obtain the fname string and keep it in memory
      // concatenated path and filename
      char tmpFPath[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      getLocalFullPathname(payloadPtr, tmpFPath);
      DPRINTF("Fattrib flag: %x, new attributes: %x\n", fattrFlag, fattrNew);
      DPRINTF("Getting attributes of file: %s\n", tmpFPath);

      // Get the attributes of the file
      FILINFO fno;
      FRESULT fr = f_stat(tmpFPath, &fno);
      uint32_t errorCode = GEMDOS_EOK;
      if (fr != FR_OK) {
        DPRINTF("ERROR: Could not get file attributes (%d)\r\n", fr);
        errorCode = GEMDOS_EFILNF;

      } else {
        uint32_t fattrST = sdcard_attribsFAT2ST(fno.fattrib);
        // Inquire answers with what the file has. Set answers with what it was
        // asked to set: that is what TOS's own Fattrib returns (`xchmod` ends
        // with `return mod & 0xff`), and what Hatari's GEMDOS drive returns.
        // The Compendium says "the file's old attributes", and contradicts
        // itself in the same entry; the ROM and Hatari agree, so they win.
        errorCode = (fattrFlag == FATTRIB_INQUIRE) ? fattrST : fattrNew;
        char fattrSTStr[7] = "";
        sdcard_getAttribsSTStr(fattrSTStr, fattrST);
        if (fattrFlag == FATTRIB_INQUIRE) {
          DPRINTF("File attributes: %s\n", fattrSTStr);
        } else {
          // WE will assume here FATTRIB_SET
          // Set the attributes of the file
          char fattrSTStr[7] = "";
          sdcard_getAttribsSTStr(fattrSTStr, fattrNew);
          DPRINTF("New file attributes: %s\n", fattrSTStr);
          BYTE fattrFatFSNew = (BYTE)sdcard_attribsST2FAT(fattrNew);
          fr = f_chmod(tmpFPath, fattrFatFSNew, AM_RDO | AM_HID | AM_SYS);
          if (fr != FR_OK) {
            DPRINTF("ERROR: Could not set file attributes (%d)\r\n", fr);
            errorCode = GEMDOS_EACCDN;
          }
        }
      }
      WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FATTRIB_STATUS,
                              errorCode);
      break;
    }
    case GEMDRVEMUL_FRENAME_CALL: {
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d3
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d4
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d5
      // Obtain the src name from the payload
      char *origin = (char *)payloadPtr;
      char frename_fname_src[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      char frename_fname_dst[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      COPY_AND_CHANGE_ENDIANESS_BLOCK16(origin, frename_fname_src,
                                        GEMDRIVE_MAX_FOLDER_LENGTH);
      COPY_AND_CHANGE_ENDIANESS_BLOCK16(origin + GEMDRIVE_MAX_FOLDER_LENGTH,
                                        frename_fname_dst,
                                        GEMDRIVE_MAX_FOLDER_LENGTH);
      // DPRINTF("Renaming file: %s to %s\n", frename_fname_src,
      // frename_fname_dst);
      // getLocalFullPathname(payloadPtr,frename_fname_src);
      //  getLocalFullPathname(payloadPtr,frename_fname_dst);
      // DPRINTF("Renaming file: %s to %s\n", frename_fname_src,
      // frename_fname_dst);

      char drive_src[3] = {0};
      char folders_src[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      char filePattern_src[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      char drive_dst[3] = {0};
      char folders_dst[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      char filePattern_dst[GEMDRIVE_MAX_FOLDER_LENGTH] = {0};
      int statusCode = GEMDOS_EOK;
      sdcard_splitFullpath(frename_fname_src, drive_src, folders_src,
                           filePattern_src);
      DPRINTF("Drive: %s, Folders: %s, FilePattern: %s\n", drive_src,
              folders_src, filePattern_src);
      sdcard_splitFullpath(frename_fname_dst, drive_dst, folders_dst,
                           filePattern_dst);
      DPRINTF("Drive: %s, Folders: %s, FilePattern: %s\n", drive_dst,
              folders_dst, filePattern_dst);

      if (strcasecmp(drive_src, drive_dst) != 0) {
        DPRINTF("ERROR: Different drives\n");

        statusCode = GEMDOS_EPTHNF;
      } else {
        DPRINTF("Renaming file: %s to %s\n", frename_fname_src,
                frename_fname_dst);
        getLocalFullPathname(payloadPtr, frename_fname_src);
        payloadPtr += GEMDRIVE_MAX_FOLDER_LENGTH /
                      2;  // GEMDRIVE_MAX_FOLDER_LENGTH * 2 bytes per uint16_t
        getLocalFullPathname(payloadPtr, frename_fname_dst);
        DPRINTF("Renaming file: %s to %s\n", frename_fname_src,
                frename_fname_dst);
        // Rename the file
        FRESULT fr = f_rename(frename_fname_src, frename_fname_dst);
        if (fr != FR_OK) {
          DPRINTF("ERROR: Could not rename file (%d)\r\n", fr);
          if (fr == FR_DENIED) {
            DPRINTF("ERROR: Not enough premissions to rename file\n");
            statusCode = GEMDOS_EACCDN;
          } else if (fr == FR_NO_PATH) {
            DPRINTF("ERROR: Folder does not exist\n");
            statusCode = GEMDOS_EPTHNF;
          } else if (fr == FR_NO_FILE) {
            DPRINTF("ERROR: File does not exist\n");
            statusCode = GEMDOS_EFILNF;
          } else if (fr == FR_EXIST) {
            DPRINTF("ERROR: File already exists\n");
            statusCode = GEMDOS_EACCDN;
          } else {
            DPRINTF("ERROR: Internal error\n");
            statusCode = GEMDOS_EINTRN;
          }
        } else {
          DPRINTF("File renamed\n");
          statusCode = GEMDOS_EOK;
        }
      }
      WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FRENAME_STATUS,
                              statusCode);
      break;
    }
    case GEMDRVEMUL_FDATETIME_CALL: {
      uint16_t fdatetimeFlag =
          TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);  // d3 register
      uint16_t fdatetimeFD =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM16(payloadPtr);  // d4 register
      uint16_t DOSDate =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM16(payloadPtr);  // d5 low register
      uint16_t DOSTime =
          TPROTO_GET_NEXT16_PAYLOAD_PARAM16(payloadPtr);  // d5 high register
      DPRINTF("Fdatetime flag: %x, fd: %x, time: %x, date: %x\n", fdatetimeFlag,
              fdatetimeFD, DOSTime, DOSDate);

      FileDescriptors *fDes = getFileByFD(fdescriptors, fdatetimeFD);
      if (fDes == NULL) {
        DPRINTF("ERROR: File descriptor not found\n");
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FDATETIME_STATUS,
                                GEMDOS_EIHNDL);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FDATETIME_DATE,
                                0);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_FDATETIME_TIME,
                                0);
      } else {
        if (fdatetimeFlag == FDATETIME_INQUIRE) {
          DPRINTF("Inquire file date and time: %s fd: %d\n", fDes->fpath,
                  fdatetimeFD);
          FILINFO fno;
          FRESULT ferr;
          ferr = f_stat(fDes->fpath, &fno);
          if (ferr == FR_OK) {
            // File information is now in fno
#if defined(_DEBUG) && (_DEBUG != 0)
            // Save some memory and cycles if not in debug mode
            // Convert the date and time
            unsigned int year = (fno.fdate >> 9);
            unsigned int month = (fno.fdate >> 5) & 0x0F;
            unsigned int day = fno.fdate & 0x1F;

            unsigned int hour = fno.ftime >> 11;
            unsigned int minute = (fno.ftime >> 5) & 0x3F;
            unsigned int second = (fno.ftime & 0x1F);

            DPRINTF("Get file date and time: %02d:%02d:%02d %02d/%02d/%02d\n",
                    hour, minute, second * 2, day, month, year + 1980);
#endif
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_STATUS, GEMDOS_EOK);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_DATE, fno.fdate);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_TIME, fno.ftime);
          } else {
            DPRINTF(
                "ERROR: Could not get file date and time from file %s "
                "(%d)\r\n",
                fDes->fpath, ferr);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_STATUS, GEMDOS_EFILNF);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_DATE, 0);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_TIME, 0);
          }
        } else {
          DPRINTF("Modify file date and time: %s fd: %d\n", fDes->fpath,
                  fdatetimeFD);
#if defined(_DEBUG) && (_DEBUG != 0)
          // Save some memory and cycles if not in debug mode
          // Convert the date and time
          unsigned int year = (DOSDate >> 9);
          unsigned int month = (DOSDate >> 5) & 0x0F;
          unsigned int day = DOSDate & 0x1F;

          unsigned int hour = DOSTime >> 11;
          unsigned int minute = (DOSTime >> 5) & 0x3F;
          unsigned int second = (DOSTime & 0x1F);

          DPRINTF("Show in hex the values: %02x:%02x:%02x %02x/%02x/%02x\n",
                  hour, minute, second, day, month, year);
          DPRINTF("File date and time: %02d:%02d:%02d %02d/%02d/%02d\n", hour,
                  minute, second * 2, day, month, year + 1980);
#endif
          FILINFO fno;
          fno.fdate = DOSDate;
          fno.ftime = DOSTime;
          // f_close stamps a file written through this handle with the time
          // it closes, over the one set here: write out what is pending
          // first, so the date set is the one the file keeps.
          FRESULT ferr = f_sync(&fDes->fobject);
          if (ferr == FR_OK) {
            ferr = f_utime(fDes->fpath, &fno);
          }
          if (ferr == FR_OK) {
            // File exists and date and time set
            // So now we can return the status
            DPRINTF(
                "Set the file date and time: %02d:%02d:%02d "
                "%02d/%02d/%02d\n",
                hour, minute, second * 2, day, month, year + 1980);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_STATUS, GEMDOS_EOK);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_DATE, 0);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_TIME, 0);
          } else {
            DPRINTF(
                "ERROR: Could not set file date and time to file %s "
                "(%d)\r\n",
                fDes->fpath, ferr);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_STATUS, GEMDOS_EFILNF);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_DATE, 0);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                    GEMDRIVE_FDATETIME_TIME, 0);
          }
        }
      }
      break;
    }

    case GEMDRVEMUL_READ_BUFF_CALL: {
      uint16_t fd =
          TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);  // file descriptor (d3)
      uint32_t totalBytes = TPROTO_GET_NEXT32_PAYLOAD_PARAM32(
          payloadPtr);  // total bytes requested (d4)
      uint32_t pendingBytes = TPROTO_GET_NEXT32_PAYLOAD_PARAM32(
          payloadPtr);  // pending bytes to read (d5)

      DPRINTF("Read buffer FD=%u, total=0x%08x, pending=0x%08x\n", fd,
              totalBytes, pendingBytes);

      // Show open files
#if defined(_DEBUG) && (_DEBUG != 0)
      printFDs(fdescriptors);
#endif
      // Obtain the file descriptor
      FileDescriptors *file = getFileByFD(fdescriptors, fd);
      if (!file) {
        DPRINTF("ERROR: FD %u not found\n", fd);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_READ_BYTES,
                                GEMDOS_EIHNDL);
        break;
      }

      FSIZE_t offset = file->offset;
      FRESULT res = syncFileOffsetIfNeeded(file);
      if (res != FR_OK) {
        DPRINTF("ERROR: f_lseek failed (%d)\n", res);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_READ_BYTES,
                                GEMDOS_EINTRN);
        break;
      }

      // Determine how many bytes to read this call
      UINT toRead = (pendingBytes > DEFAULT_FOPEN_READ_BUFFER_SIZE)
                        ? DEFAULT_FOPEN_READ_BUFFER_SIZE
                        : pendingBytes;
      DPRINTF("Reading 0x%x bytes at offset 0x%x\n", toRead, offset);

      // Zero-fill the shared buffer region
      // memset((void *)(memorySharedAddress + GEMDRIVE_READ_BUFF), 0,
      //        DEFAULT_FOPEN_READ_BUFFER_SIZE);
      UINT bytesRead = 0;
      res = f_read(&file->fobject,
                   (void *)(memorySharedAddress + GEMDRIVE_READ_BUFF), toRead,
                   &bytesRead);
      if (res != FR_OK) {
        DPRINTF("ERROR: f_read failed (%d)\n", res);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_READ_BYTES,
                                GEMDOS_EINTRN);
      } else {
        // Advance internal offset
        file->offset += bytesRead;
        uint32_t newOffset = file->offset;
        DPRINTF("Read %u bytes, new offset=0x%x\n", bytesRead, newOffset);

        // Ensure proper endianness for ST
        CHANGE_ENDIANESS_BLOCK16(memorySharedAddress + GEMDRIVE_READ_BUFF,
                                 bytesRead + (bytesRead & 1));

        // Return actual bytes read
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_READ_BYTES,
                                bytesRead);
      }
      break;
    }
    case GEMDRVEMUL_WRITE_BUFF_CALL: {
      uint16_t writebuff_fd =
          TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);  // d3 register
      // d4 carries the chunk sequence the ST read from GEMDRIVE_WRITE_CHK.
      // A retried chunk re-sends the sequence of its first attempt, so it can
      // be told apart from the next chunk, which the data alone cannot.
      uint32_t writebuff_chunk_seq =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);  // d4
      uint32_t writebuff_pending_bytes_to_write =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);  // d5
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);              // skip d5 register
      DPRINTF(
          "Write buffering file with fd: x%x, chunk_seq: x%08x, "
          "pending_bytes_to_write: x%08x\n",
          writebuff_fd, writebuff_chunk_seq, writebuff_pending_bytes_to_write);
      // Obtain the file descriptor
      FileDescriptors *file = getFileByFD(fdescriptors, writebuff_fd);
      if (file == NULL) {
        DPRINTF("ERROR: File descriptor not found\n");
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_WRITE_BYTES,
                                GEMDOS_EIHNDL);
      } else if (writebuff_chunk_seq != 0 &&
                 writebuff_chunk_seq == file->last_write_seq) {
        // The same chunk again: the write already happened, only the answer
        // was lost. Report what it wrote and do not touch the file --
        // appending it a second time duplicates the chunk and loses the tail
        // of the file.
        uint32_t replay_bytes = file->last_write_bytes;
        DPRINTF("Repeat of write chunk x%08x, answering x%x again\n",
                writebuff_chunk_seq, replay_bytes);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_WRITE_BYTES,
                                replay_bytes);
      } else {
        uint32_t writebuff_offset = file->offset;
        UINT bytes_write = 0;
        FRESULT ferr = syncFileOffsetIfNeeded(file);
        if (ferr != FR_OK) {
          DPRINTF("ERROR: Could not change write offset of the file (%d)\r\n",
                  ferr);
          WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_WRITE_BYTES,
                                  GEMDOS_EINTRN);
        } else {
          // Only write DEFAULT_FWRITE_BUFFER_SIZE bytes at a time
          uint16_t buff_size =
              writebuff_pending_bytes_to_write > DEFAULT_FWRITE_BUFFER_SIZE
                  ? DEFAULT_FWRITE_BUFFER_SIZE
                  : writebuff_pending_bytes_to_write;
          // Transform buffer's words from little endian to big endian
          // inline
          uint16_t *target = payloadPtr;
          // Change the endianness of the bytes read
          CHANGE_ENDIANESS_BLOCK16(target, (buff_size + 1) & ~1);
          // Write the bytes
          DPRINTF("Write x%x bytes from the file at offset x%x\n", buff_size,
                  writebuff_offset);
#if defined(_DEBUG) && (_DEBUG != 0)
          uint32_t writeStartUs = time_us_32();
          if (gemdrive_failWriteIfRequested()) {
            ferr = FR_DISK_ERR;
          } else
#endif
            ferr = f_write(&file->fobject, (void *)target, buff_size,
                           &bytes_write);
#if defined(_DEBUG) && (_DEBUG != 0)
          // The ST waits a bounded time for each chunk's answer, then
          // retries; a write that comes close explains a retry before it
          // happens. FAT updates and cluster allocation cause the spikes.
          uint32_t writeUs = time_us_32() - writeStartUs;
          if (writeUs > GEMDRIVE_SLOW_WRITE_US) {
            DPRINTF("Slow SD write: %lu us for x%x bytes at offset x%lx\n",
                    (unsigned long)writeUs, buff_size,
                    (unsigned long)writebuff_offset);
          }
#endif
          if (ferr != FR_OK) {
            DPRINTF("ERROR: Could not write file (%d)\r\n", ferr);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_WRITE_BYTES,
                                    GEMDOS_EINTRN);
          } else {
            // Update the offset of the file
            file->offset += bytes_write;
            // Remember the accepted chunk before answering: if this answer is
            // the one that gets lost, the retry has to find it here. Then bump
            // the served sequence so the next chunk reads a fresh number.
            file->last_write_seq = writebuff_chunk_seq;
            file->last_write_bytes = bytes_write;
            writeChunkSeq++;
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_WRITE_CHK,
                                    writeChunkSeq);
            WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_WRITE_BYTES,
                                    bytes_write);
#if defined(_DEBUG) && (_DEBUG != 0)
            // The data is committed and the memo stored; delaying here loses
            // the answer (the token ACK follows this handler), which is what
            // the dedup must survive.
            gemdrive_stallIfRequested();
#endif
          }
        }
      }
      break;
    }
    case GEMDRVEMUL_WRITE_BUFF_CHECK: {
      uint16_t writebuff_fd =
          TPROTO_GET_PAYLOAD_PARAM16(payloadPtr);  // d3 register
      uint32_t writebuff_forward_bytes =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);  // d4 register

      DPRINTF("Write buffering confirm fd: x%x, forward: x%08x\n", writebuff_fd,
              writebuff_forward_bytes);
      // Obtain the file descriptor
      FileDescriptors *file = getFileByFD(fdescriptors, writebuff_fd);
      if (file == NULL) {
        DPRINTF("ERROR: File descriptor not found\n");
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                GEMDRIVE_WRITE_CONFIRM_STATUS, GEMDOS_EIHNDL);
      } else {
        // Update the offset of the file
        file->offset += writebuff_forward_bytes;
        file->seek_dirty = true;
        uint32_t current_offset = file->offset;
        DPRINTF("New offset: x%x after writing x%x bytes\n", current_offset,
                writebuff_forward_bytes);
        WRITE_AND_SWAP_LONGWORD(memorySharedAddress,
                                GEMDRIVE_WRITE_CONFIRM_STATUS, GEMDOS_EOK);
      }
      break;
    }
    case GEMDRVEMUL_PEXEC_CALL: {
      // We need to read the a0 from the parameters list. The only one.
      uint32_t pexec_stack_addr = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);  // a0

      uint16_t *payloadPtrBuff =
          payloadPtr + 6;  // Move the pointer to
                           // the start of the buffer (6 words)

      payloadPtrBuff =
          payloadPtrBuff + 4;  // Move the pointer to the position of the
                               // parameters in the buffer (4 words)
      uint16_t pexec_mode =
          TPROTO_GET_PAYLOAD_PARAM16(payloadPtrBuff);  // 8(a0)

      payloadPtrBuff++;

      uint32_t pexec_fname =
          SWAP_LONGWORD(TPROTO_GET_PAYLOAD_PARAM32(payloadPtrBuff));  // 10(a0)

      payloadPtrBuff += 2;

      uint32_t pexec_cmdline =
          SWAP_LONGWORD(TPROTO_GET_PAYLOAD_PARAM32(payloadPtrBuff));  // 14(a0)

      payloadPtrBuff += 2;

      uint32_t pexec_envstr =
          SWAP_LONGWORD(TPROTO_GET_PAYLOAD_PARAM32(payloadPtrBuff));  // 18(a0)
      DPRINTF("Pexec call:\n");
      DPRINTF("+- mode: %x\n", pexec_mode);
      DPRINTF("+- stack addr: %x\n", pexec_stack_addr);
      DPRINTF("+- fname: %x\n", pexec_fname);
      DPRINTF("+- cmdline: %x\n", pexec_cmdline);
      DPRINTF("+- envstr: %x\n", pexec_envstr);
      DPRINTF("+------------------------------------\n");

      WRITE_WORD(memorySharedAddress, GEMDRIVE_PEXEC_MODE, pexec_mode);
      WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_PEXEC_STACK_ADDR,
                              pexec_stack_addr);
      WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_PEXEC_FNAME,
                              pexec_fname);
      WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_PEXEC_CMDLINE,
                              pexec_cmdline);
      WRITE_AND_SWAP_LONGWORD(memorySharedAddress, GEMDRIVE_PEXEC_ENVSTR,
                              pexec_envstr);

      break;
    }
    case GEMDRVEMUL_SAVE_BASEPAGE: {
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d3
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d4
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d5
      // Copy the from the shared memory the basepagea está to pexec_pd
      DPRINTF("Saving basepage\n");
      PD *origin = (PD *)(payloadPtr);
      // Reserve and copy the memory from origin to pexec_pd
      if (pexec_pd == NULL) {
        pexec_pd = (PD *)(memorySharedAddress + GEMDRIVE_EXEC_PD);
      }
      // The ST sends the basepage, 256 bytes: sizeof(PD) is larger here (its
      // p_curdir is a word array), and copying that much read past the payload
      // and wrote past the buffer, over whatever the window holds next.
      memcpy(pexec_pd, origin, GEMDRIVE_EXEC_PD_SIZE);
      DPRINTF("pexec_pd->p_lowtpa: %x\n", SWAP_LONGWORD(pexec_pd->p_lowtpa));
      DPRINTF("pexec_pd->p_hitpa: %x\n", SWAP_LONGWORD(pexec_pd->p_hitpa));
      DPRINTF("pexec_pd->p_tbase: %x\n", SWAP_LONGWORD(pexec_pd->p_tbase));
      DPRINTF("pexec_pd->p_tlen: %x\n", SWAP_LONGWORD(pexec_pd->p_tlen));
      DPRINTF("pexec_pd->p_dbase: %x\n", SWAP_LONGWORD(pexec_pd->p_dbase));
      DPRINTF("pexec_pd->p_dlen: %x\n", SWAP_LONGWORD(pexec_pd->p_dlen));
      DPRINTF("pexec_pd->p_bbase: %x\n", SWAP_LONGWORD(pexec_pd->p_bbase));
      DPRINTF("pexec_pd->p_blen: %x\n", SWAP_LONGWORD(pexec_pd->p_blen));
      DPRINTF("pexec_pd->p_xdta: %x\n", SWAP_LONGWORD(pexec_pd->p_xdta));
      DPRINTF("pexec_pd->p_parent: %x\n", SWAP_LONGWORD(pexec_pd->p_parent));
      DPRINTF("pexec_pd->p_hflags: %x\n", SWAP_LONGWORD(pexec_pd->p_hflags));
      DPRINTF("pexec_pd->p_env: %x\n", SWAP_LONGWORD(pexec_pd->p_env));
      DPRINTF("pexec_pd->p_1fill\n");
      DPRINTF("pexec_pd->p_curdrv: %x\n", SWAP_LONGWORD(pexec_pd->p_curdrv));
      DPRINTF("pexec_pd->p_uftsize: %x\n", SWAP_LONGWORD(pexec_pd->p_uftsize));
      DPRINTF("pexec_pd->p_uft: %x\n", SWAP_LONGWORD(pexec_pd->p_uft));
      DPRINTF("pexec_pd->p_cmdlin: %x\n", SWAP_LONGWORD(pexec_pd->p_cmdlin));

      break;
    }
    case GEMDRVEMUL_SAVE_EXEC_HEADER: {
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d3
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d4
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d5
      // Copy the from the shared memory the basepage to pexec_exec_header
      DPRINTF("Saving exec header\n");
      ExecHeader *origin = (ExecHeader *)(payloadPtr);
      // Reserve and copy the memory from origin to pexec_exec_header
      if (pexec_exec_header == NULL) {
        pexec_exec_header =
            (ExecHeader *)(memorySharedAddress + GEMDRIVE_EXEC_HEADER);
      }
      memcpy(pexec_exec_header, origin, sizeof(ExecHeader));
      DPRINTF("pexec_exec->magic: %x\n", pexec_exec_header->magic);
      DPRINTF("pexec_exec->text: %x\n",
              (uint32_t)(pexec_exec_header->text_h << 16 |
                         pexec_exec_header->text_l));
      DPRINTF("pexec_exec->data: %x\n",
              (uint32_t)(pexec_exec_header->data_h << 16 |
                         pexec_exec_header->data_l));
      DPRINTF("pexec_exec->bss: %x\n",
              (uint32_t)(pexec_exec_header->bss_h << 16 |
                         pexec_exec_header->bss_l));
      DPRINTF("pexec_exec->syms: %x\n",
              (uint32_t)(pexec_exec_header->syms_h << 16 |
                         pexec_exec_header->syms_l));
      DPRINTF("pexec_exec->reserved1: %x\n",
              (uint32_t)(pexec_exec_header->reserved1_h << 16 |
                         pexec_exec_header->reserved1_l));
      DPRINTF("pexec_exec->prgflags: %x\n",
              (uint32_t)(pexec_exec_header->prgflags_h << 16 |
                         pexec_exec_header->prgflags_l));
      DPRINTF("pexec_exec->absflag: %x\n", pexec_exec_header->absflag);
      break;
    }
    default: {
      DPRINTF("ERROR: Unknown command: %x\n", lastProtocol->command_id);
      uint32_t d3 = TPROTO_GET_PAYLOAD_PARAM32(payloadPtr);  // d3 register
      DPRINTF("DEBUG: %x\n", d3);
      uint32_t d4 =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);  // d4 register
      DPRINTF("DEBUG: %x\n", d4);
      uint32_t d5 =
          TPROTO_GET_NEXT32_PAYLOAD_PARAM32(payloadPtr);  // d5 register
      DPRINTF("DEBUG: %x\n", d5);
      TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);  // skip d5 register
      uint8_t *payloadShowBytesPtr = (uint8_t *)payloadPtr;
      printPayload(payloadShowBytesPtr);

      break;
    }
  }
}
