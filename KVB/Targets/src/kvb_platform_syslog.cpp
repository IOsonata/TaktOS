// Buffered KVB output. Only the runner writes or drains this log.
#include <string.h>
#include "syslog.h"
#include "kvb_config.h"
#include "kvb_platform_port.h"

#ifdef KVB_USB_CDC
DevIntrf_t *KvbUsbConsoleWait(void);
#else
#include "coredev/uart.h"
extern UART g_Uart;
#endif

// A private instance keeps flushes in the runner, outside the UART ISR.
static SysLog_t s_Log;
alignas(4) static uint8_t s_LogMem[SYSLOG_MEMSIZE(8, KVB_LOG_BUFFER_SIZE)];
static const SysLogCfg_t s_LogCfg = {
	.pMem = s_LogMem,
	.MemSize = sizeof(s_LogMem),
	.RecordLen = KVB_LOG_BUFFER_SIZE,
	.bBlocking = true,
};

#ifdef KVB_LOG_REPLAY
// Metadata and summary, plus BEGIN, RESULT, metrics and END per test.
// Keep the bytes separately because flushing SysLog consumes its records.
static char s_History[(12 + KVB_MAX_REGISTERED_TESTS *
	(3 + KVB_MAX_METRICS_PER_TEST)) * KVB_LOG_BUFFER_SIZE];
static size_t s_Used;
static bool s_Truncated;
#endif

bool KvbLogInit(void)
{
	return SysLogInitNoTimer(&s_Log, &s_LogCfg, nullptr, 0, 0);
}

void kvb_platform_log_flush(void)
{
#ifdef KVB_USB_CDC
	DevIntrf_t *sink = KvbUsbConsoleWait();
#else
	DevIntrf_t *sink = g_Uart;
#endif

	// A partial write stays in SysLog's transfer buffer. Keep the same
	// sink until it drains so a retry continues at the accepted offset.
	SysLogSetSink(&s_Log, sink, 0);
	while (s_Log.TxLen || CFifoUsed(s_Log.hFifo))
	{
#ifdef KVB_USB_CDC
		KvbUsbConsoleWait();
#endif
		SysLogFlush(&s_Log);
	}
	SysLogSetSink(&s_Log, nullptr, 0);
#ifdef KVB_USB_CDC
	while (!DeviceIntrfWaitTxComplete(sink, 1))
	{
		KvbUsbConsoleWait();
	}
#endif
}

static void KvbLogQueue(const char *data, size_t len)
{
	int count;

	while (len)
	{
		if (!CFifoAvail(s_Log.hFifo))
		{
			kvb_platform_log_flush();
		}
		count = len < KVB_LOG_BUFFER_SIZE ? (int)len : (int)KVB_LOG_BUFFER_SIZE - 1;
		SysLogPrintf(&s_Log, "%.*s", count, data);
		data += count;
		len -= count;
	}
}

void kvb_platform_log_write(const char *data, size_t len)
{
	if (!data || !len)
	{
		return;
	}
#ifdef KVB_LOG_REPLAY
	if (!s_Truncated && len <= sizeof(s_History) - s_Used)
	{
		memcpy(s_History + s_Used, data, len);
		s_Used += len;
	}
	else
	{
		s_Truncated = true;
	}
#endif
	KvbLogQueue(data, len);
}

#ifdef KVB_LOG_REPLAY
void kvb_platform_log_poll(void)
{
	static const char warning[] = "KVB log replay truncated\r\n";
	uint8_t ch;
	bool replay = false;

	// Drain CRLF as one request. Replay only in the runner's idle loop.
	while (g_Uart.Rx(&ch, 1) == 1)
	{
		if (ch == '\r' || ch == '\n')
		{
			replay = true;
		}
	}
	if (replay)
	{
		KvbLogQueue(s_History, s_Used);
		if (s_Truncated)
		{
			KvbLogQueue(warning, sizeof(warning) - 1);
		}
		kvb_platform_log_flush();
	}
}
#endif
