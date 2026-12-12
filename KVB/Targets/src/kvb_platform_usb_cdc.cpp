// IOsonata USB CDC output for the KVB runner. Wait for the terminal before starting.
#include "app_evt_handler.h"
#include "coredev/interrupt.h"
#include "usb/usbd_cdc.h"
#include "kvb_platform_port.h"

static UsbdCdc s_Cdc;
alignas(4) static uint8_t s_Events[APPEVT_HANDLER_QUE_MEMSIZE(16)];
alignas(4) static uint8_t s_Rx[USB_INTRF_RXMEM_SIZE(2, USB_CTRLR_PKT_LEN_MAX(0, BULK))];
alignas(4) static uint8_t s_Tx[CFIFO_MEMSIZE(1024)];

static const UsbdCdcCfg_t s_CdcCfg = {
	.DevNo = 0,
	.bBlocking = true,
	.RxFifoMemSize = sizeof(s_Rx),
	.pRxFifoMem = s_Rx,
	.TxFifoMemSize = sizeof(s_Tx),
	.pTxFifoMem = s_Tx,
};

static const UsbCfg_t s_UsbCfg = {
	.DevNo = 0,
	.Mode = USB_MODE_DEVICE,
	.Vid = 0x1209,
	.Pid = 0x0001,
	.DevVer = 0x0100,
	.pManufacturer = "I-SYST",
	.pProduct = "TaktOS KVB",
	.pFuncName = "KVB console",
	.IntPrio = IRQ_PRIO_LOW,
	.DeviceClass = USB_DEVCLASS_MISC,
	.DeviceSubClass = 2,
	.DeviceProtocol = 1,
	.MaxPower = 100,
};

static void KvbUsbProcess(void)
{
	UsbCheckStatus();
	AppEvtHandlerExec();
}

DevIntrf_t *KvbUsbConsoleWait(void)
{
	do
	{
		KvbUsbProcess();
	} while (!s_Cdc.IsPortOpen());

	return s_Cdc.Data();
}

bool KvbUsbConsoleInit(void)
{
	static const char prompt[] = "Press Enter to start KVB\r\n";
	static const char banner[] = "KVB USB console ready, starting kernel\r\n";
	uint8_t input[USB_CTRLR_PKT_LEN_MAX(0, BULK)];
	int sent = 0;
	int n;
	int count;
	int i;

	if (!AppEvtHandlerInit(s_Events, sizeof(s_Events)) ||
		!UsbInit(&s_UsbCfg) || !s_Cdc.Init(s_CdcCfg) || !UsbEnable(0))
	{
		return false;
	}

	// A host can assert DTR before a terminal is reading the port.
	// Consume complete CDC packets, ignoring input while DTR is low.
	for (;;)
	{
		KvbUsbProcess();
		count = s_Cdc.Rx(0, input, sizeof(input));
		if (!s_Cdc.IsPortOpen())
		{
			sent = 0;
			continue;
		}
		if (sent < (int)sizeof(prompt) - 1)
		{
			n = s_Cdc.Tx(0, (const uint8_t *)prompt + sent, sizeof(prompt) - 1 - sent);
			if (n > 0)
			{
				sent += n;
			}
		}
		for (i = 0; i < count; ++i)
		{
			if (input[i] == '\r' || input[i] == '\n')
			{
				kvb_platform_log_write(banner, sizeof(banner) - 1);
				kvb_platform_log_flush();
				return true;
			}
		}
	}
}
