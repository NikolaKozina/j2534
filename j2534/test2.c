/*
 * test2.c: Linux console app to test receiving all CAN frames - std and
 *          ext ID frames - with Taxtrix OpenPort 2.0 logger on USB port.
 *
 */
#include "j2534.h"

#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Protocol IDs are not defined in this j2534.h, so keep them local. */
#define J2534_PROTO_J1850VPW     1UL
#define J2534_PROTO_J1850PWM     2UL
#define J2534_PROTO_ISO9141      3UL
#define J2534_PROTO_ISO14230     4UL
#define J2534_PROTO_CAN          5UL
#define J2534_PROTO_ISO15765     6UL
#define J2534_PROTO_SCI_A_ENGINE 7UL
#define J2534_PROTO_SCI_A_TRANS  8UL
#define J2534_PROTO_SCI_B_ENGINE 9UL
#define J2534_PROTO_SCI_B_TRANS  10UL

/* Common J2534 CAN connect flags (not defined in this j2534.h). */
#define J2534_CAN_29BIT_ID 0x00000100UL
#define J2534_CAN_ID_BOTH  0x00000800UL

static volatile sig_atomic_t g_stop = 0;

static void on_sigint(int sig)
{
  (void)sig;
  g_stop = 1;
}

static const char *j2534_err_str(int32_t status)
{
  switch ((enum j2534_error)status) {
    case J2534_NOERROR:
      return "J2534_NOERROR";
    case J2534_ERR_NOT_SUPPORTED:
      return "J2534_ERR_NOT_SUPPORTED";
    case J2534_ERR_INVALID_CHANNEL_ID:
      return "J2534_ERR_INVALID_CHANNEL_ID";
    case J2534_ERR_INVALID_PROTOCOL_ID:
      return "J2534_ERR_INVALID_PROTOCOL_ID";
    case J2534_ERR_NULL_PARAMETER:
      return "J2534_ERR_NULL_PARAMETER";
    case J2534_ERR_INVALID_IOCTL_VALUE:
      return "J2534_ERR_INVALID_IOCTL_VALUE";
    case J2534_ERR_INVALID_FLAGS:
      return "J2534_ERR_INVALID_FLAGS";
    case J2534_ERR_FAILED:
      return "J2534_ERR_FAILED";
    case J2534_ERR_DEVICE_NOT_CONNECTED:
      return "J2534_ERR_DEVICE_NOT_CONNECTED";
    case J2534_ERR_TIMEOUT:
      return "J2534_ERR_TIMEOUT";
    case J2534_ERR_INVALID_MSG:
      return "J2534_ERR_INVALID_MSG";
    case J2534_ERR_INVALID_TIME_INTERVAL:
      return "J2534_ERR_INVALID_TIME_INTERVAL";
    case J2534_ERR_EXCEEDED_LIMIT:
      return "J2534_ERR_EXCEEDED_LIMIT";
    case J2534_ERR_INVALID_MSG_ID:
      return "J2534_ERR_INVALID_MSG_ID";
    case J2534_ERR_DEVICE_IN_USE:
      return "J2534_ERR_DEVICE_IN_USE";
    case J2534_ERR_INVALID_IOCTL_ID:
      return "J2534_ERR_INVALID_IOCTL_ID";
    case J2534_ERR_BUFFER_EMPTY:
      return "J2534_ERR_BUFFER_EMPTY";
    case J2534_ERR_BUFFER_FULL:
      return "J2534_ERR_BUFFER_FULL";
    case J2534_ERR_BUFFER_OVERFLOW:
      return "J2534_ERR_BUFFER_OVERFLOW";
    case J2534_ERR_PIN_INVALID:
      return "J2534_ERR_PIN_INVALID";
    case J2534_ERR_CHANNEL_IN_USE:
      return "J2534_ERR_CHANNEL_IN_USE";
    case J2534_ERR_MSG_PROTOCOL_ID:
      return "J2534_ERR_MSG_PROTOCOL_ID";
    case J2534_ERR_INVALID_FILTER_ID:
      return "J2534_ERR_INVALID_FILTER_ID";
    case J2534_ERR_NO_FLOW_CONTROL:
      return "J2534_ERR_NO_FLOW_CONTROL";
    case J2534_ERR_NOT_UNIQUE:
      return "J2534_ERR_NOT_UNIQUE";
    case J2534_ERR_INVALID_BAUDRATE:
      return "J2534_ERR_INVALID_BAUDRATE";
    case J2534_ERR_INVALID_DEVICE_ID:
      return "J2534_ERR_INVALID_DEVICE_ID";
    default:
      return "J2534_ERR_UNKNOWN";
  }
}

static void print_last_error_if_any(void)
{
  char buf[256];
  memset(buf, 0, sizeof(buf));
  (void)PassThruGetLastError(buf);
  if (buf[0] != '\0') {
    printf("  LastError: %s\n", buf);
  }
}

static uint32_t be32_to_u32(const unsigned char *p)
{
  return ((uint32_t)p[0] << 24) |
         ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) |
         (uint32_t)p[3];
}

static void print_can_frame(const PASSTHRU_MSG *m)
{
  uint32_t raw_id;
  uint32_t can_id;
  unsigned long payload_offset = 4;
  unsigned long payload_len;
  int is_ext = 0;

  if (m == NULL) {
    return;
  }

  if (m->DataSize < 4) {
    printf("RX short msg: DataSize=%lu RxStatus=0x%08lx TxFlags=0x%08lx\n",
           m->DataSize, m->RxStatus, m->TxFlags);
    return;
  }

  raw_id = be32_to_u32(m->Data);
  if ((m->RxStatus & J2534_CAN_29BIT_ID) != 0UL ||
      (m->TxFlags & J2534_CAN_29BIT_ID) != 0UL) {
    is_ext = 1;
  }

  can_id = is_ext ? (raw_id & 0x1FFFFFFFUL) : (raw_id & 0x7FFUL);
  payload_len = m->DataSize - payload_offset;

  printf("ts=%lu proto=%lu %s id=0x%0*lX dlc=%lu data",
         m->Timestamp,
         m->ProtocolID,
         is_ext ? "EXT" : "STD",
         is_ext ? 8 : 3,
         (unsigned long)can_id,
         payload_len);

  for (unsigned long i = 0; i < payload_len; ++i) {
    printf(" %02X", m->Data[payload_offset + i]);
  }

  printf("  [RxStatus=0x%08lx TxFlags=0x%08lx ExtraDataIndex=%lu]\n",
         m->RxStatus, m->TxFlags, m->ExtraDataIndex);
}
static int32_t install_pass_all_filter(unsigned long channelID,
  unsigned long txflags,
	unsigned long *outFilterID)
{
	PASSTHRU_MSG mask;
	PASSTHRU_MSG pattern;
	unsigned long filter_id = 0;

	// memset(&mask, 0, sizeof(mask));
	// memset(&pattern, 0, sizeof(pattern));

	mask.ProtocolID = J2534_PROTO_CAN;
	pattern.ProtocolID = J2534_PROTO_CAN;

	/* ID field only */
	mask.DataSize = 4;
	pattern.DataSize = 4;

  /* PASS_FILTER with mask=0 and pattern=0 matches everything.
    NOTE: this stack uses TxFlags in the filter; for extended frames you
    must set txflags = J2534_CAN_29BIT_ID.
  */
  mask.ProtocolID = J2534_PROTO_CAN;
  mask.TxFlags    = txflags;
  mask.DataSize   = 4;

  pattern.ProtocolID = J2534_PROTO_CAN;
  pattern.TxFlags    = txflags;
  pattern.DataSize   = 4;

  memset(mask.Data, 0, 4);
	memset(pattern.Data, 0, 4);

	int32_t st = PassThruStartMsgFilter(channelID,
		(unsigned long)J2534_PASS_FILTER,
		&mask, &pattern,
		NULL,
		&filter_id);

	if (st == J2534_NOERROR) {
		if (outFilterID)
			*outFilterID = filter_id;
		return J2534_NOERROR;
	}

	/* Helpful debug */
	char desc[256];
	memset(desc, 0, sizeof(desc));
	(void)PassThruGetLastError(desc);
	printf("PassThruStartMsgFilter failed: %d (%s) lastError='%s'\n",
		st, j2534_err_str(st), desc);

	return st;
}

int main(int argc, char **argv)
{
  int32_t status;
  unsigned long device_id = 0;
  unsigned long channel_id = 0;
  unsigned long fid_std = 0;
  //unsigned long fid_ext = 0;
  const void *device_name = NULL;
  unsigned long connect_flags = 0UL;
  unsigned long bitrate = 500000UL;

  if (argc > 1 && argv[1] != NULL && argv[1][0] != '\0') {
    device_name = argv[1];
  }

  if (argc > 2) {
    if (strcmp(argv[2], "ext") == 0) {
      connect_flags = J2534_CAN_29BIT_ID;
    } else if (strcmp(argv[2], "both") == 0) {
      connect_flags = J2534_CAN_29BIT_ID | J2534_CAN_ID_BOTH;
    } else if (strcmp(argv[2], "std") == 0) {
      connect_flags = 0UL;
    }
  }

  printf("using '%s' flag(s)...\n", argv[2]);

  signal(SIGINT, on_sigint);

  printf("Opening device (name=%s)...\n",
         device_name ? (const char *)device_name : "NULL");
  status = PassThruOpen(device_name, &device_id);
  if (status != J2534_NOERROR) {
    printf("PassThruOpen failed: %d (%s)\n", status, j2534_err_str(status));
    print_last_error_if_any();
    return 1;
  }
  printf("Opened device_id=%lu\n", device_id);

  printf("Connecting raw CAN at %lu bps (flags=0x%08lx)...\n",
         bitrate, connect_flags);
  status = PassThruConnect(device_id,
                           J2534_PROTO_CAN,
                           connect_flags,
                           bitrate,
                           &channel_id);
  if (status != J2534_NOERROR) {
    printf("PassThruConnect failed: %d (%s)\n", status, j2534_err_str(status));
    print_last_error_if_any();
    (void)PassThruClose(device_id);
    return 1;
  }
  printf("Connected channel_id=%lu\n", channel_id);

  /* Install pass-all filter */
	status = install_pass_all_filter(channel_id, 0, &fid_std);
	if (status != J2534_NOERROR) {
		(void)PassThruDisconnect(channel_id);
		(void)PassThruClose(device_id);
    printf("Failed to install pass-all filter with 11-bit IDs\n");
		return 1;
	}
  printf("Filter installed (pass-all std): =%lu\n", fid_std);

  /* NOTE: seems with Tactrix as long as you connected with both-can-IDs flags
   * second filter does nothing, you will get std and ext CAN-ID'ed frames.
  status = install_pass_all_filter(channel_id, J2534_CAN_29BIT_ID, &fid_ext);
	if (status != J2534_NOERROR) {
		(void)PassThruDisconnect(channel_id);
		(void)PassThruClose(device_id);
    printf("Failed to install pass-all filter with 29-bit IDs\n");
		return 1;
	}
  */

  printf("Listening for incoming CAN frames... (Ctrl+C to stop)\n");
  while (!g_stop) {
    PASSTHRU_MSG msgs[8];
    unsigned long num_msgs = 8;

    memset(msgs, 0, sizeof(msgs));

    status = PassThruReadMsgs(channel_id, msgs, &num_msgs, 200UL);

    if (status == J2534_ERR_TIMEOUT) {
      continue;
    }

    if (status != J2534_NOERROR) {
      printf("PassThruReadMsgs failed: %d (%s), num_msgs=%lu\n",
             status, j2534_err_str(status), num_msgs);
      print_last_error_if_any();
      break;
    }

    if (num_msgs == 0) {
      continue;
    }

    for (unsigned long i = 0; i < num_msgs; ++i) {
      print_can_frame(&msgs[i]);
    }
  }

  printf("Stopping...\n");

  status = PassThruStopMsgFilter(channel_id, fid_std);
  if (status != J2534_NOERROR) {
    printf("PassThruStopMsgFilter failed: %d (%s)\n",
           status, j2534_err_str(status));
    print_last_error_if_any();
  }

  status = PassThruDisconnect(channel_id);
  if (status != J2534_NOERROR) {
    printf("PassThruDisconnect failed: %d (%s)\n",
           status, j2534_err_str(status));
    print_last_error_if_any();
  }

  status = PassThruClose(device_id);
  if (status != J2534_NOERROR) {
    printf("PassThruClose failed: %d (%s)\n", status, j2534_err_str(status));
    print_last_error_if_any();
    return 1;
  }

  printf("Done.\n");
  return 0;
}
