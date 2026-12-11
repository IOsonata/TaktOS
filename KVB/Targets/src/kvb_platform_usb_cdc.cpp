// IOsonata USB CDC output for the KVB runner. Opening the port starts the run.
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

bool KvbUsbConsoleInit(void)
{
	static const char banner[] = "KVB USB console ready, starting kernel\r\n";

	if (!AppEvtHandlerInit(s_Events, sizeof(s_Events)) ||
		!UsbInit(&s_UsbCfg) || !s_Cdc.Init(s_CdcCfg) || !UsbEnable(0))
	{
		return false;
	}
	while (!s_Cdc.IsPortOpen())
	{
		KvbUsbProcess();
	}
	kvb_platform_log_write(banner, sizeof(banner) - 1);
	kvb_platform_log_flush();
	return true;
}

void kvb_platform_log_write(const char *data, size_t len)
{
	int sent;

	while (len > 0 && s_Cdc.IsPortOpen())
	{
		KvbUsbProcess();
		// KVB passes one formatted line or its newline per call.
		sent = s_Cdc.Tx(0, (const uint8_t *)data, (int)len);
		if (sent < 0)
		{
			return;
		}
		data += sent;
		len -= sent;
	}
}

void kvb_platform_log_flush(void)
{
	// The byte FIFO releases bytes on the endpoint completion interrupt.
	while (s_Cdc.IsPortOpen() && !DeviceIntrfWaitTxComplete(s_Cdc.Data(), 1))
	{
		KvbUsbProcess();
	}
}
