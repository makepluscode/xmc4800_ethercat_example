/*
 * Licensed under the GNU General Public License version 2 with exceptions. See
 * LICENSE file in the project root for full license information
 */

#include <string.h>
#include <stdio.h>
#include "ecat_slv.h"
#include "utypes.h"
#include "xmc_gpio.h"
#include "SEGGER_RTT.h"

#ifndef XMC4800_F144x2048
#    define XMC4800_F144x2048
#endif

#ifdef XMC4800_F144x2048
#    define P_LED1 P5_9  /* LED1 for EtherCAT state indication */
#    define P_LED2 P5_8  /* LED2 for EtherCAT control/state */
#    define P_BTN P15_12
#endif

#ifdef XMC4300_F100x256
#    define P_LED P4_1
#    define P_BTN P3_4
#endif

// /* fSYS=fCPU at 12MHz (from system_XMC4800.c) */
#define OSCHP_FREQUENCY 12000000U
#define TIMER_1S 1 * (OSCHP_FREQUENCY)

/* EtherCAT state definitions */
#define ESC_STATE_INIT      0x01
#define ESC_STATE_PREOP     0x02
#define ESC_STATE_SAFEOP    0x04
#define ESC_STATE_OP        0x08

/* LED blink pattern for state indication */
static uint32_t led_blink_counter = 0;

extern void ESC_eep_handler(void);

/* Global buffer used by SOES when no overrides are specified for Rx and TxPDO_update.
 * Needs to be decleared, since otherwise we are running into linker issues.
 */
uint8_t rxpdo[1] = {0};
uint8_t txpdo[1] = {0};

/* Application variables */
_Objects    Obj;


static const XMC_GPIO_CONFIG_t gpio_config_btn = {.mode = XMC_GPIO_MODE_INPUT_INVERTED_PULL_UP,
                                                  .output_level = 0,
                                                  .output_strength = 0};

static const XMC_GPIO_CONFIG_t gpio_config_led = {.mode = XMC_GPIO_MODE_OUTPUT_PUSH_PULL,
                                                  .output_level = XMC_GPIO_OUTPUT_LEVEL_LOW,
                                                  .output_strength = XMC_GPIO_OUTPUT_STRENGTH_STRONG_SOFT_EDGE};

static const XMC_GPIO_CONFIG_t gpio_config_led2 = {.mode = XMC_GPIO_MODE_OUTPUT_PUSH_PULL,
                                                   .output_level = XMC_GPIO_OUTPUT_LEVEL_LOW,
                                                   .output_strength = XMC_GPIO_OUTPUT_STRENGTH_STRONG_SOFT_EDGE};

void cb_get_inputs(void)
{
    Obj.Buttons.Button1 = XMC_GPIO_GetInput(P_BTN);
}

void cb_set_outputs(void)
{
    extern _ESCvar ESCvar;
    static uint8_t last_state = 0xFF;
    static uint32_t heartbeat_counter = 0;

    led_blink_counter++;
    heartbeat_counter++;

    /* Log state changes */
    if (ESCvar.ALstatus != last_state)
    {
        last_state = ESCvar.ALstatus;

        switch (ESCvar.ALstatus)
        {
            case ESC_STATE_INIT:
                printf("[STATE] INIT\n");
                break;
            case ESC_STATE_PREOP:
                printf("[STATE] PREOP\n");
                break;
            case ESC_STATE_SAFEOP:
                printf("[STATE] SAFEOP\n");
                break;
            case ESC_STATE_OP:
                printf("[STATE] OP - Running\n");
                break;
            default:
                printf("[STATE] Unknown (0x%02X)\n", ESCvar.ALstatus);
                break;
        }
    }

    /* Heartbeat every 5 seconds (assuming ~1ms callback) */
    if (heartbeat_counter >= 5000)
    {
        heartbeat_counter = 0;
        printf("[ALIVE] %lu sec | State: ", led_blink_counter / 1000);

        switch (ESCvar.ALstatus)
        {
            case ESC_STATE_INIT:   printf("INIT"); break;
            case ESC_STATE_PREOP:  printf("PREOP"); break;
            case ESC_STATE_SAFEOP: printf("SAFEOP"); break;
            case ESC_STATE_OP:     printf("OP"); break;
            default:               printf("0x%02X", ESCvar.ALstatus); break;
        }

        printf(" | LED: %s | BTN: %s\n",
               Obj.LEDgroup0.LED0 ? "ON" : "OFF",
               Obj.Buttons.Button1 ? "PRESSED" : "RELEASED");
    }
}

void cb_state_change (uint8_t * as, uint8_t * an)
{
   if (*as == SAFEOP_TO_OP)
   {
      printf("[TRANSITION] SAFEOP -> OP\n");
      printf("[INFO] PDO communication active - watch for [RX]/[TX] messages\n");
      /* Enable watchdog interrupt */
      ESC_ALeventmaskwrite (ESC_ALeventmaskread() | ESCREG_ALEVENT_WD);
   }
   else if (*as == PREOP_TO_SAFEOP)
   {
      printf("[TRANSITION] PREOP -> SAFEOP\n");
      /* Write initial input data requried if an input only slave,
       * otherwise the SM3 will never occur.
       */
      DIG_process (DIG_PROCESS_INPUTS_FLAG);
   }
}

void RxPDO_update_override()
{
    static uint8_t last_rxpdo = 0xFF;

    ESC_read(ESC_SM2_sma, &rxpdo[0], ESCvar.ESC_SM2_sml);
    memcpy(&Obj.LEDgroup0.LED0, &rxpdo[0], sizeof(uint8_t));

    /* Log when data changes */
    if (rxpdo[0] != last_rxpdo)
    {
        last_rxpdo = rxpdo[0];
        printf("[RX] Master -> Slave: LED = %s (0x%02X)\n",
               Obj.LEDgroup0.LED0 ? "ON" : "OFF", rxpdo[0]);
    }
}

void TxPDO_update_override()
{
    static uint8_t last_txpdo = 0xFF;

    memcpy(&txpdo[0], &Obj.Buttons.Button1, sizeof(uint8_t));

    /* Log when data changes */
    if (txpdo[0] != last_txpdo)
    {
        last_txpdo = txpdo[0];
        printf("[TX] Slave -> Master: BTN = %s (0x%02X)\n",
               Obj.Buttons.Button1 ? "PRESSED" : "RELEASED", txpdo[0]);
    }

    ESC_write(ESC_SM3_sma, &txpdo[0], ESCvar.ESC_SM3_sml);
}

/* Setup of DC */
uint16_t dc_checker (void)
{
   /* Indicate we run DC */
   ESCvar.dcsync = 1;
   /* Fetch the sync counter limit (SDO10F1) */
   ESCvar.synccounterlimit = Obj.ErrorSettings.SyncErrorCounterLimit;
   return 0;
}


void soes(void* arg)
{
    /* Initialize Segger RTT for logging - use WriteString to force initialization */
    SEGGER_RTT_WriteString(0, "\n=== XMC4800 EtherCAT Slave ===\n");

    /* Setup config hooks */
    static esc_cfg_t config = {.user_arg = NULL,
                               .use_interrupt = 0,
                               .watchdog_cnt = 5000,
                               .set_defaults_hook = NULL,
                               .pre_state_change_hook = NULL,
                               .post_state_change_hook = cb_state_change,
                               .application_hook = NULL,
                               .safeoutput_override = NULL,
                               .pre_object_download_hook = NULL,
                               .post_object_download_hook = NULL,
                               .rxpdo_override = RxPDO_update_override,
                               .txpdo_override = TxPDO_update_override,
                               .esc_hw_interrupt_enable = NULL,
                               .esc_hw_interrupt_disable = NULL,
                               .esc_hw_eep_handler = ESC_eep_handler,
                               .esc_check_dc_handler = dc_checker};

    printf("[INIT] Firmware starting...\n");

    // configure I/O
    XMC_GPIO_Init(P_BTN, &gpio_config_btn);
    XMC_GPIO_Init(P_LED1, &gpio_config_led);
    XMC_GPIO_Init(P_LED2, &gpio_config_led2);
    printf("[INIT] GPIO configured (Button: P15.12)\n");

    ecat_slv_init(&config);
    printf("[INIT] EtherCAT slave ready\n");
    printf("[INFO] Entering main loop...\n");
    printf("[INFO] PDO message logging enabled:\n");
    printf("       [RX] = Master -> Slave (LED control)\n");
    printf("       [TX] = Slave -> Master (Button state)\n\n");

    extern _ESCvar ESCvar;
    static uint32_t heartbeat_counter = 0;
    static uint32_t loop_counter = 0;

    while (1)
    {
        ecat_slv();

        /* Heartbeat every ~50000 loops (approximately 5 seconds) */
        if (++loop_counter >= 50000)
        {
            loop_counter = 0;
            heartbeat_counter++;

            printf("[ALIVE] %lu | State: ", heartbeat_counter * 5);

            switch (ESCvar.ALstatus)
            {
                case ESC_STATE_INIT:   printf("INIT"); break;
                case ESC_STATE_PREOP:  printf("PREOP"); break;
                case ESC_STATE_SAFEOP: printf("SAFEOP"); break;
                case ESC_STATE_OP:     printf("OP"); break;
                default:               printf("0x%02X", ESCvar.ALstatus); break;
            }

            printf(" | LED: %s | BTN: %s\n",
                   Obj.LEDgroup0.LED0 ? "ON" : "OFF",
                   Obj.Buttons.Button1 ? "PRESSED" : "RELEASED");
        }
    }
}

int main(void)
{
    /* Initialize RTT ASAP - this creates the RTT Control Block */
    SEGGER_RTT_WriteString(0, "RTT initialized in main()\n");

    soes(NULL);
    return 0;
}
