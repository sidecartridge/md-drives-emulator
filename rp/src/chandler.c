/**
 * File: chandler.c
 * Author: Diego Parrilla Santamaría
 * Date: November 2023-April 2025
 * Copyright: 2023 2025 - GOODDATA LABS SL
 * Description: Command Handler for the SidecarTridge protocol
 */

#include "chandler.h"

#include "blink.h"
#include "commemul.h"

static TransmissionProtocol pendingProtocol;
static bool protocolPending = false;

// The last command run and the answer it got. A send that timed out on the ST
// is sent again with the same token, since the seed only moves when the RP
// answers; by then the RP may have run the first copy, and the ST taken that
// answer and gone on. Running the second copy as well raced the ST: an ACSI
// read filled the image buffer again while the ST was copying it. A command
// identical to the last one run, token included, is answered again instead.
static TransmissionProtocol lastRunProtocol;
static bool lastRunValid = false;
static uint64_t lastRunAnswer = 0;
// A command queued over SWD (debug builds) carries whatever token was typed:
// two the same in a row are two commands.
static bool pendingInjected = false;

static uint32_t incrementalCmdCount = 0;

static uintptr_t memorySharedAddress = 0;
static uintptr_t memoryRandomTokenAddress = 0;
static uintptr_t memoryRandomTokenSeedAddress = 0;

// Head of the callback list
static CommandCallbackNode *callbackListHead = NULL;

static inline void __not_in_flash_func(chandler_clear_pending_protocol)(void) {
  pendingProtocol.command_id = 0;
  pendingProtocol.payload_size = 0;
  pendingProtocol.bytes_read = 0;
  pendingProtocol.final_checksum = 0;
  protocolPending = false;
  pendingInjected = false;
}

static inline bool __not_in_flash_func(chandler_pending_is_last_run)(void) {
  if (!lastRunValid || pendingInjected) {
    return false;
  }
  if ((lastRunProtocol.command_id != pendingProtocol.command_id) ||
      (lastRunProtocol.payload_size != pendingProtocol.payload_size) ||
      (lastRunProtocol.final_checksum != pendingProtocol.final_checksum)) {
    return false;
  }
  // The payload starts with the token.
  return memcmp(lastRunProtocol.payload, pendingProtocol.payload,
                tprotocol_clamp_payload_size(pendingProtocol.payload_size)) ==
         0;
}

static inline bool __not_in_flash_func(chandler_protocol_matches_pending)(
    const TransmissionProtocol *protocol, uint16_t size) {
  if (!protocolPending) {
    return false;
  }

  if ((pendingProtocol.command_id != protocol->command_id) ||
      (pendingProtocol.payload_size != protocol->payload_size) ||
      (pendingProtocol.final_checksum != protocol->final_checksum)) {
    return false;
  }

  return memcmp(pendingProtocol.payload, protocol->payload, size) == 0;
}

void __not_in_flash_func(chandler_init)() {
  DPRINTF("Initializing Command Handler...\n");  // Print alwayse

  memorySharedAddress = (uintptr_t)&__rom_in_ram_start__;
  memoryRandomTokenAddress = memorySharedAddress + CHANDLER_RANDOM_TOKEN_OFFSET;
  memoryRandomTokenSeedAddress =
      memorySharedAddress + CHANDLER_RANDOM_TOKEN_SEED_OFFSET;
  chandler_clear_pending_protocol();
  lastRunValid = false;
}

/**
 * @brief Register a callback
 *
 * Adds the callback to the linked list of callbacks.
 *
 * @param cb The callback function to register.
 */
void __not_in_flash_func(chandler_addCB)(CommandCallback cb) {
  if (!cb) return;
  CommandCallbackNode *node = malloc(sizeof(*node));
  if (!node) {
    // Registered once while emulation starts, before anything else grows the
    // heap, so this is not expected; but a driver whose callback is missing
    // would ignore every command sent to it, so say so.
    DPRINTF("ERROR: out of memory registering a command handler\n");
    return;
  }
  node->cb = cb;
  node->next = NULL;
  if (!callbackListHead) {
    callbackListHead = node;
  } else {
    CommandCallbackNode *cur = callbackListHead;
    while (cur->next) cur = cur->next;
    cur->next = node;
  }
}

/**
 * @brief CommandCallback that handles the protocol command received.
 *
 * This callback copy the content of the protocol to the last_protocol
 * structure. The last_protocol_valid flag is set to true to indicate that the
 * last_protocol structure contains a valid protocol. We return to the
 * dma_irq_handler_lookup function to continue asap with the next
 *
 * @param protocol The TransmissionProtocol structure containing the protocol
 * information.
 */
static inline void __not_in_flash_func(handle_protocol_command)(
    const TransmissionProtocol *protocol) {
  uint16_t size = tprotocol_clamp_payload_size(protocol->payload_size);

  if (protocolPending) {
    if (!chandler_protocol_matches_pending(protocol, size)) {
      DPRINTF("Ignoring protocol %04x (%u bytes) while %04x is pending\n",
              protocol->command_id, protocol->payload_size,
              pendingProtocol.command_id);
    }
    return;
  }

  tprotocol_copy_safely(&pendingProtocol, protocol);
  protocolPending = true;
}

#if defined(_DEBUG) && (_DEBUG != 0)
// Debug-only entry point for tools/dev/swd.py: queue a protocol command as if
// the ST had sent it, so the next chandler_loop() dispatches it normally.
bool chandler_injectProtocol(uint16_t commandId, const uint16_t *payload,
                             uint16_t payloadSize) {
  if (protocolPending) {
    return false;
  }
  uint16_t size = tprotocol_clamp_payload_size(payloadSize);
  pendingProtocol.command_id = commandId;
  pendingProtocol.payload_size = size;
  pendingProtocol.bytes_read = size;
  pendingProtocol.final_checksum = 0;
  memset(pendingProtocol.payload, 0, sizeof(pendingProtocol.payload));
  memcpy(pendingProtocol.payload, payload, (size + 1u) & ~1u);
  protocolPending = true;
  pendingInjected = true;
  DPRINTF("Injected command %04x (%u bytes)\n", commandId, (unsigned int)size);
  return true;
}
#endif

static inline void __not_in_flash_func(handle_protocol_checksum_error)(
    const TransmissionProtocol *protocol) {
  DPRINTF(
      "Checksum error detected (CommandID=%x, Size=%x, Bytes Read=%x, "
      "Chksum=%x, RTOKEN=%x)\n",
      protocol->command_id, protocol->payload_size, protocol->bytes_read,
      protocol->final_checksum, TPROTO_GET_RANDOM_TOKEN(protocol->payload));
}

static inline void __not_in_flash_func(chandler_consume_rom3_sample)(
    uint16_t sample) {
  uint16_t addr_lsb = (uint16_t)(sample ^ CHANDLER_ADDRESS_HIGH_BIT);

  tprotocol_parse(addr_lsb, handle_protocol_command,
                  handle_protocol_checksum_error);
}

// Invoke this function to process the commands from the active loop in the
// main function
void __not_in_flash_func(chandler_loop)() {
  commemul_poll(chandler_consume_rom3_sample);

  if (!protocolPending) {
    // No command to process
    return;
  }

  // Shared by all commands
  // Read the random token from the command and increment the payload
  // pointer to the first parameter available in the payload
  uint32_t randomToken = TPROTO_GET_RANDOM_TOKEN(pendingProtocol.payload);
  uint16_t *payloadPtr = (uint16_t *)pendingProtocol.payload;
  uint16_t commandId = pendingProtocol.command_id;
  if ((commandId == 0) && (pendingProtocol.payload_size == 0) &&
      (pendingProtocol.final_checksum == 0)) {
    // Invalid command, clear the pending slot and return
    DPRINTF("Invalid command received. Ignoring.\n");
    chandler_clear_pending_protocol();
    return;
  }

  // DPRINTF("Command ID: %4x. Size: %d. Random token: 0x%08X,
  // Checksum:0x%04X\n",
  //         pendingProtocol.command_id, pendingProtocol.payload_size,
  //         randomToken, pendingProtocol.final_checksum);

  if (chandler_pending_is_last_run()) {
    DPRINTF("Command %04x sent again (token %08lX): answered, not run\n",
            commandId, (unsigned long)randomToken);
    TPROTO_SET_RANDOM_TOKEN64(memoryRandomTokenAddress, lastRunAnswer);
    chandler_clear_pending_protocol();
    return;
  }
  // As it came, before a handler can change it.
  lastRunValid = false;
  if (!pendingInjected) {
    tprotocol_copy_safely(&lastRunProtocol, &pendingProtocol);
  }

  // Jump the random token
  TPROTO_NEXT32_PAYLOAD_PTR(payloadPtr);

  // #if defined(_DEBUG) && (_DEBUG != 0)
  //     uint16_t *ptr = ((uint16_t *)(lastProtocol).payload);

  //     // Jump the random token
  //     TPROTO_NEXT32_PAYLOAD_PTR(ptr);

  //     // Read the payload parameters
  //     uint16_t payloadSizeTmp = 4;
  //     if ((lastProtocol.payload_size > payloadSizeTmp) &&
  //         (lastProtocol.payload_size <= CHANDLER_PARAMETERS_MAX_SIZE)) {
  //       DPRINTF("Payload D3: 0x%04X\n", TPROTO_GET_PAYLOAD_PARAM32(ptr));
  //       TPROTO_NEXT32_PAYLOAD_PTR(ptr);
  //     }
  //     payloadSizeTmp += 4;
  //     if ((lastProtocol.payload_size > payloadSizeTmp) &&
  //         (lastProtocol.payload_size <= CHANDLER_PARAMETERS_MAX_SIZE)) {
  //       DPRINTF("Payload D4: 0x%04X\n", TPROTO_GET_PAYLOAD_PARAM32(ptr));
  //       TPROTO_NEXT32_PAYLOAD_PTR(ptr);
  //     }
  //     payloadSizeTmp += 4;
  //     if ((lastProtocol.payload_size > payloadSizeTmp) &&
  //         (lastProtocol.payload_size <= CHANDLER_PARAMETERS_MAX_SIZE)) {
  //       DPRINTF("Payload D5: 0x%04X\n", TPROTO_GET_PAYLOAD_PARAM32(ptr));
  //       TPROTO_NEXT32_PAYLOAD_PTR(ptr);
  //     }
  //     payloadSizeTmp += 4;
  //     if ((lastProtocol.payload_size > payloadSizeTmp) &&
  //         (lastProtocol.payload_size <= CHANDLER_PARAMETERS_MAX_SIZE)) {
  //       DPRINTF("Payload D6: 0x%04X\n", TPROTO_GET_PAYLOAD_PARAM32(ptr));
  //       TPROTO_NEXT32_PAYLOAD_PTR(ptr);
  //     }
  // #endif

  for (CommandCallbackNode *cur = callbackListHead; cur; cur = cur->next) {
    if (cur->cb) cur->cb(&pendingProtocol, payloadPtr);
  }
  // DPRINTF("Command %x executed.IncrementalCmdCount: %x.",
  //         lastProtocol.command_id, incrementalCmdCount);
  incrementalCmdCount++;
  lastRunAnswer = (((uint64_t)incrementalCmdCount) << 32) | randomToken;
  TPROTO_SET_RANDOM_TOKEN64(memoryRandomTokenAddress, lastRunAnswer);
  lastRunValid = !pendingInjected;

  chandler_clear_pending_protocol();
#if defined(CYW43_WL_GPIO_LED_PIN)
  // Only after the answer: on a Pico W the LED is a bus transaction to the
  // Wi-Fi chip, and the ST is waiting for the token above.
  blink_activityPulse();
#endif
}
