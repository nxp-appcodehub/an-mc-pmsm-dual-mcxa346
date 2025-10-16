/*
 * Copyright 2016, Freescale Semiconductor, Inc.
 * Copyright 2016-2025 NXP
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "mc_periph_init.h"
#include "freemaster.h"
#include "freemaster_serial_lpuart.h"
#include "pin_mux.h"
#include "peripherals.h"
#include "fsl_gpio.h"
#include "fsl_lpuart.h"
#include "fsl_device_registers.h"
#include "fsl_debug_console.h"
#include "m1_sm_snsless.h"
#include "m2_sm_snsless.h"
#include "clock_config.h"
#include "board.h"

/*******************************************************************************
 * Definitions
 ******************************************************************************/
/* Version info */
#define MCRSP_VER "2.0.0" /* motor control package version */

/* Example's feature set in form of bits inside ui16featureSet.
   This feature set is expected to be growing over time.
   ... | FEATURE_S_RAMP | FEATURE_FIELD_WEAKENING | FEATURE_ENC
*/
#define FEATURE_ENC (1)               /* Encoder feature flag */
#define FEATURE_FIELD_WEAKENING (0)   /* Field weakening feature flag */
#define FEATURE_S_RAMP (0)            /* S-ramp feature flag */

#define FEATURE_SET (FEATURE_ENC << (0) | \
                     FEATURE_FIELD_WEAKENING << (1) | \
                     FEATURE_S_RAMP << (2))

/* Macro for correct Cortex CM0 / CM4 end of interrupt */
#define M1_END_OF_ISR \
    {                 \
        __DSB();      \
        __ISB();      \
    }

/* CPU load measurement SysTick START / STOP macros */
#define SYSTICK_START_COUNT() (SysTick->VAL = SysTick->LOAD)
#define SYSTICK_STOP_COUNT(par1)   \
    uint32_t val  = SysTick->VAL;  \
    uint32_t load = SysTick->LOAD; \
    par1          = load - val

static void BOARD_Init(void);
static void BOARD_InitSysTick(void);
static void init_freemaster_lpuart(void);
static void DemoSpeedStimulator1(void);
static void DemoSpeedStimulator2(void);
static void SetSpeed(float_t fltSpeedCmd, mcdef_pmsm_t *sDrive);

static inline __attribute__((always_inline))
void SetAppSwitch(bool_t bValue, mcdef_pmsm_t *sDrive)
{
	*sDrive->psAppSwitch = bValue;
}

/*******************************************************************************
 * Variables
 ******************************************************************************/

/* CPU load measurement using Systick */
uint32_t g_ui32NumberOfCycles_M1	= 0U;
uint32_t g_ui32MaxNumberOfCycles_M1	= 0U;
uint32_t g_ui32NumberOfCycles_M2    = 0U;
uint32_t g_ui32MaxNumberOfCycles_M2 = 0U;
uint32_t g_ui32NumberOfCycles_SLOW1    = 0U;
uint32_t g_ui32MaxNumberOfCycles_SLOW1 = 0U;
uint32_t g_ui32NumberOfCycles_SLOW2    = 0U;
uint32_t g_ui32MaxNumberOfCycles_SLOW2 = 0U;

uint16_t ui16i = 0;
uint32_t adc0_isr_cnt = 0;
uint32_t adc1_isr_cnt = 0;
uint32_t ctimer0_isr_cnt = 0;

/* Demo mode enabled/disabled */
bool_t bM1DemoModeSpeed = FALSE;
bool_t bM2DemoModeSpeed = FALSE;

/* Used for demo mode */
static uint32_t ui32M1SpeedStimulatorCnt    = 0U;
static uint32_t ui32M2SpeedStimulatorCnt    = 0U;

/* Structure used in FM to get required ID's */
app_ver_t g_sAppIdFM = {
    "",                       /* User Path 1- the highest priority */
    "../source",       /* User Path 2 */
    "frdmmcxa346",    /* board id */
    "pmsm_snsless", /* example id */
    MCRSP_VER,      /* sw version */
    FEATURE_SET,    /* example's feature-set */
};

/*******************************************************************************
 * Prototypes
 ******************************************************************************/


/*******************************************************************************
 * Code
 ******************************************************************************/

/*!
 * @brief   Application main function processing peripheral function calling and
 *          infinite loop
 *
 * @param   void
 *
 * @return  none
 */
int main(void)
{
    /*Accessing ID structure to prevent optimization*/
    g_sAppIdFM.ui16FeatureSet = FEATURE_SET;

    uint32_t ui32PrimaskReg;

    /* Disable all interrupts before peripherals are initialized */
    ui32PrimaskReg = DisableGlobalIRQ();

    /* Disable demo mode after reset */
    bM1DemoModeSpeed    = FALSE;
    ui32M1SpeedStimulatorCnt = 0U;
    bM2DemoModeSpeed    = FALSE;
    ui32M2SpeedStimulatorCnt = 0U;

    /* Init board hardware. */
    BOARD_Init();

    /* FreeMASTER communication layer initialization */
    init_freemaster_lpuart();

    /* FreeMASTER initialization */
    FMSTR_Init();

	/* RTCESL MAU initialization */
	RTCESL_MAU_Init();

    /* Initialize peripheral motor control driver for motor M1 */
    MCDRV_Init();

    /* SysTick initialization for CPU load measurement */
    BOARD_InitSysTick();

    /* Turn off application */
    SetAppSwitch(FALSE, &g_sM1Drive);
    SetAppSwitch(FALSE, &g_sM2Drive);

    /* Enable interrupts  */
    EnableIRQ(BOARD_SW2_IRQ);
    EnableIRQ(BOARD_SW3_IRQ);
    EnableGlobalIRQ(ui32PrimaskReg);

    /* Start PWM */
    g_sM1Pwm3ph.pui32PwmBaseAddress->MCTRL |= PWM_MCTRL_RUN(0xF);
    g_sM2Pwm3ph.pui32PwmBaseAddress->MCTRL |= PWM_MCTRL_RUN(0xF);

    /* Infinite loop */
    while (1)
    {
        /* FreeMASTER Polling function */
        FMSTR_Poll();
    }
}


/*!
 * @brief   ADC ISR called with 100us period processes
 *           - motor M1 fast application machine function
 *           - demo mode if enabled
 *
 * @param   void
 *
 * @return  none
 */
RAM_FUNC_LIB
void ADC0_IRQHandler(void)
{
    uint32_t ui32PrimaskReg;

    /* Disable all interrupts before peripherals are initialized */
    ui32PrimaskReg = DisableGlobalIRQ();

    /* Clear the TCOMP INT flag */
    ADC0->STAT |= ADC_STAT_TCOMP_INT(1);

    TP0_ON;

    /* Start CPU tick number couting */
    SYSTICK_START_COUNT();

    SM_StateMachineFast(&g_sM1Ctrl);

    /* Stop CPU tick number couting and store actual and maximum ticks */
    SYSTICK_STOP_COUNT(g_ui32NumberOfCycles_M1);
    g_ui32MaxNumberOfCycles_M1 =
        g_ui32NumberOfCycles_M1 > g_ui32MaxNumberOfCycles_M1 ? g_ui32NumberOfCycles_M1 : g_ui32MaxNumberOfCycles_M1;

    if(0 == ((adc0_isr_cnt++) & 0xf))
    {
        /* Start CPU tick number couting */
        SYSTICK_START_COUNT();

        /* M1 Slow StateMachine call */
        SM_StateMachineSlow(&g_sM1Ctrl);

        SYSTICK_STOP_COUNT(g_ui32NumberOfCycles_SLOW1);
        g_ui32MaxNumberOfCycles_SLOW1 =
            g_ui32NumberOfCycles_SLOW1 > g_ui32MaxNumberOfCycles_SLOW1 ? g_ui32NumberOfCycles_SLOW1 : g_ui32MaxNumberOfCycles_SLOW1;
    }

    /* Enable interrupts  */
    EnableGlobalIRQ(ui32PrimaskReg);

    /* Call FreeMASTER recorder */
    FMSTR_Recorder(0);

    TP0_OFF;

    /* Add empty instructions for correct interrupt flag clearing */
    M1_END_OF_ISR;
}

/*!
 * @brief   ADC ISR called with 100us period processes
 *           - motor M2 fast application machine function
 *           - demo mode if enabled
 *
 * @param   void
 *
 * @return  none
 */
RAM_FUNC_LIB
void ADC1_IRQHandler(void)
{
    uint32_t ui32PrimaskReg;

    /* Disable all interrupts before peripherals are initialized */
    ui32PrimaskReg = DisableGlobalIRQ();

    /* Clear the TCOMP INT flag */
    ADC1->STAT |= ADC_STAT_TCOMP_INT(2);

    TP1_ON;

    /* Start CPU tick number couting */
    SYSTICK_START_COUNT();

    SM_StateMachineFast(&g_sM2Ctrl);

    /* Stop CPU tick number couting and store actual and maximum ticks */
    SYSTICK_STOP_COUNT(g_ui32NumberOfCycles_M2);
    g_ui32MaxNumberOfCycles_M2 =
        g_ui32NumberOfCycles_M2 > g_ui32MaxNumberOfCycles_M2 ? g_ui32NumberOfCycles_M2 : g_ui32MaxNumberOfCycles_M2;

    if(0 == ((adc1_isr_cnt++) & 0xf))
    {
        /* Start CPU tick number couting */
        SYSTICK_START_COUNT();

        /* M2 Slow StateMachine call */
        SM_StateMachineSlow(&g_sM2Ctrl);

        SYSTICK_STOP_COUNT(g_ui32NumberOfCycles_SLOW2);
        g_ui32MaxNumberOfCycles_SLOW2 =
            g_ui32NumberOfCycles_SLOW2 > g_ui32MaxNumberOfCycles_SLOW2 ? g_ui32NumberOfCycles_SLOW2 : g_ui32MaxNumberOfCycles_SLOW2;
    }

    /* Enable interrupts  */
    EnableGlobalIRQ(ui32PrimaskReg);

    /* Call FreeMASTER recorder */
    FMSTR_Recorder(0);

    TP1_OFF;

    /* Add empty instructions for correct interrupt flag clearing */
    M1_END_OF_ISR;
}

/*!
 * @brief   Slow loop interrupt handler (1ms period)
 *           - motor M1 slow application machine function
 *
 * @param   void
 *
 * @return  none
 */
RAM_FUNC_LIB
void CTIMER0_IRQHandler(void)
{
    /* Clear the match interrupt flag. */
    CTIMER0->IR |= CTIMER_IR_MR0INT(1U);

    ctimer0_isr_cnt++;

    if(0 == (ctimer0_isr_cnt & 0xfff))
    {
    	g_ui32MaxNumberOfCycles_M1 = 0;
    	g_ui32MaxNumberOfCycles_M2 = 0;
    	g_ui32MaxNumberOfCycles_SLOW1 = 0;
    	g_ui32MaxNumberOfCycles_SLOW2 = 0;
    }

    TP2_ON;

    if (ui16i++ >250)ui16i = 0;

    /* Start CPU tick number couting */
    SYSTICK_START_COUNT();

    /* If M1 OR M2 in FAULT state red blinking*/
    if ((kSM_AppFault == g_sM1Ctrl.eState)||(kSM_AppFault == g_sM2Ctrl.eState))
    {
    	LED_GREEN_OFF();
    	if (kSM_AppFault == g_sM1Ctrl.eState)bM1DemoModeSpeed = FALSE;
    	if (kSM_AppFault == g_sM2Ctrl.eState)bM2DemoModeSpeed = FALSE;
        if (0 == ui16i)LED_RED_TOGGLE();
    }
    /* If M1 OR M2 in RUN state and NOT FAULT turn on red */
    else if((kSM_AppRun == g_sM1Ctrl.eState)||(kSM_AppRun == g_sM2Ctrl.eState))
    {
    	LED_GREEN_ON();
        LED_RED_OFF();
    }
    /* If M1 and M2 in STOP or INIT state turn off red */
    else
    {
    	bM1DemoModeSpeed = FALSE;
    	bM2DemoModeSpeed = FALSE;
    	LED_GREEN_OFF();
        LED_RED_ON();
    }

    /* Demo speed stimulator */
    DemoSpeedStimulator1();
    DemoSpeedStimulator2();

    /* Call FreeMASTER recorder */
    FMSTR_Recorder(0);

    TP2_OFF;

    /* Add empty instructions for correct interrupt flag clearing */
    M1_END_OF_ISR;
}

/*!
 * @brief   DemoSpeedStimulator
 *           - When demo mode is enabled it changes the required speed according
 *             to predefined profile
 *
 * @param   void
 *
 * @return  none
 */
RAM_FUNC_LIB
static void DemoSpeedStimulator1(void)
{
    if (bM1DemoModeSpeed)
    {
        ui32M1SpeedStimulatorCnt++;
        switch (ui32M1SpeedStimulatorCnt)
        {
            case 10:
            	g_sM1Drive.eControl                  = kControlMode_SpeedFOC;
            	g_sM1Drive.sMCATctrl.ui16PospeSensor = M1_MCAT_SENSORLESS_CTRL;
                break;
            case 100:
                SetSpeed(1000.0F, &g_sM1Drive);
                break;
            case 3000:
                SetSpeed(2000.0F, &g_sM1Drive);
                break;
            case 6000:
                SetSpeed(4000.0F, &g_sM1Drive);
                break;
            case 9000:
                SetSpeed(-1000.0F, &g_sM1Drive);
                break;
            case 12000:
                SetSpeed(-2000.0F, &g_sM1Drive);
                break;
            case 15000:
                SetSpeed(-4000.0F, &g_sM1Drive);
                break;
            case 18000:
                SetSpeed(800.0F, &g_sM1Drive);
                ui32M1SpeedStimulatorCnt = 0;
                break;
            default:
            	;
                break;
        }
    }
    else
    {
        ui32M1SpeedStimulatorCnt = 0U;
    }
}

RAM_FUNC_LIB
static void DemoSpeedStimulator2(void)
{
    if (bM2DemoModeSpeed)
    {
        ui32M2SpeedStimulatorCnt++;
        switch (ui32M2SpeedStimulatorCnt)
        {
            case 10:
            	g_sM2Drive.eControl                  = kControlMode_SpeedFOC;
            	g_sM2Drive.sMCATctrl.ui16PospeSensor = M2_MCAT_SENSORLESS_CTRL;
                break;
            case 100:
                SetSpeed(1000.0F, &g_sM2Drive);
                break;
            case 3000:
                SetSpeed(2000.0F, &g_sM2Drive);
                break;
            case 6000:
                SetSpeed(4000.0F, &g_sM2Drive);
                break;
            case 9000:
                SetSpeed(-1000.0F, &g_sM2Drive);
                break;
            case 12000:
                SetSpeed(-2000.0F, &g_sM2Drive);
                break;
            case 15000:
                SetSpeed(-4000.0F, &g_sM2Drive);
                break;
            case 18000:
                SetSpeed(800.0F, &g_sM2Drive);
                ui32M2SpeedStimulatorCnt = 0;
                break;
            default:
            	;
                break;
        }
    }
    else
    {
        ui32M2SpeedStimulatorCnt = 0U;
    }
}


/*!
 * @brief   Port interrupt handler
 *
 * @param   void
 *
 * @return  none
 */
RAM_FUNC_LIB
void BOARD_SW2_IRQ_HANDLER(void) {

    /* Speed demo */
    if (bM2DemoModeSpeed)
    {
        /* Stop application */
        SetSpeed(0.0F, &g_sM2Drive);
        SetAppSwitch(FALSE, &g_sM2Drive);
        bM2DemoModeSpeed = FALSE;
    }
    else
    {
        /* Start application */
        SetAppSwitch(TRUE, &g_sM2Drive);
        bM2DemoModeSpeed         = TRUE;
        ui32M2SpeedStimulatorCnt = 0;
    }

    /* Clear external interrupt flag. */
    GPIO_GpioClearInterruptFlags(BOARD_SW2_GPIO, 1U << BOARD_SW2_GPIO_PIN);

    /* Add empty instructions for correct interrupt flag clearing */
    M1_END_OF_ISR;

}

RAM_FUNC_LIB
void BOARD_SW3_IRQ_HANDLER(void) {

    /* Speed demo */
    if (bM1DemoModeSpeed)
    {
        /* Stop application */
        SetSpeed(0.0f, &g_sM1Drive);
        SetAppSwitch(FALSE, &g_sM1Drive);
        bM1DemoModeSpeed = FALSE;
    }
    else
    {
        /* Start application */
        SetAppSwitch(TRUE, &g_sM1Drive);
        bM1DemoModeSpeed         = TRUE;
        ui32M1SpeedStimulatorCnt = 0;
    }

    /* Clear external interrupt flag. */
    GPIO_GpioClearInterruptFlags(BOARD_SW3_GPIO, 1U << BOARD_SW3_GPIO_PIN);

    /* Add empty instructions for correct interrupt flag clearing */
    M1_END_OF_ISR;

}

/*!
 *@brief      SysTick initialization for CPU cycle measurement
 *
 *@param      none
 *
 *@return     none
 */
static void BOARD_InitSysTick(void)
{
    /* Initialize SysTick core timer to run free */
    /* Set period to maximum value 2^24*/
    SysTick->LOAD = 0xFFFFFF;

    /*Clock source - System Clock*/
    SysTick->CTRL |= SysTick_CTRL_CLKSOURCE_Msk;

    /*Start Sys Timer*/
    SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
}


/*!
 * @brief LPUART Module initialization (LPUART is a the standard block included e.g. in K66F)
 */
static void init_freemaster_lpuart(void)
{
    lpuart_config_t config;

    /*
     * config.baudRate_Bps = 115200U;
     * config.parityMode = kUART_ParityDisabled;
     * config.stopBitCount = kUART_OneStopBit;
     * config.txFifoWatermark = 0;
     * config.rxFifoWatermark = 1;
     * config.enableTx = false;
     * config.enableRx = false;
     */
    LPUART_GetDefaultConfig(&config);
    config.baudRate_Bps = 115200U;
    config.enableTx     = false;
    config.enableRx     = false;

    CLOCK_SetClockDiv(kCLOCK_DivLPUART2, 1u);

    LPUART_Init((LPUART_Type *)BOARD_DEBUG_UART_BASEADDR, &config, BOARD_DEBUG_UART_CLK_FREQ);

    /* Register communication module used by FreeMASTER driver. */
    FMSTR_SerialSetBaseAddress((LPUART_Type *)BOARD_DEBUG_UART_BASEADDR);

}

/*!
 * @brief   static void BOARD_Init(void)
 *           - Initialization of clocks, pins and GPIO
 *
 * @param   void
 *
 * @return  none
 */
static void BOARD_Init(void)
{
    /* Init pins set in pin_mux file */
    BOARD_InitBootPins();

    /* Initialize clock configuration */
    BOARD_InitBootClocks();

    /* Init peripherals set in peripherals file */
    BOARD_InitBootPeripherals();

}

RAM_FUNC_LIB
static void SetSpeed(float_t fltSpeedCmd, mcdef_pmsm_t *sDrive)
{
	float_t tmpflt1,tmpflt2;

	tmpflt1 = fltSpeedCmd / *sDrive->psSpeedAngularScale;
	tmpflt2 = MLIB_Abs_FLT(tmpflt1);

    if (*sDrive->psAppSwitch)
    {
        /* Set speed */
        if (tmpflt2 < sDrive->sStartUp.fltSpeedCatchUp)
        {
        	sDrive->sSpeed.fltSpeedCmd = 0.0F;
        }
        else if (tmpflt2 > sDrive->sFaultThresholds.fltSpeedNom)
        {
        	sDrive->sSpeed.fltSpeedCmd = 0.0F;
        }
        else
        {
        	sDrive->sSpeed.fltSpeedCmd = tmpflt1;
        }
    }
    else
    {
        /* Set zero speed */
    	sDrive->sSpeed.fltSpeedCmd = 0.0F;
    }
}
