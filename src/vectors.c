#include "stm32h750xx.h"
#include "boot.h"

#define VECT_IDX(x) (x + 16)
#define VECT_BOOTFUNC 13

extern unsigned long _idata; /* start address for the initialization values
                              * of the .data section */
extern unsigned long _data; /* start address for the .data section */
extern unsigned long _edata; /* end address for the .data section */
extern unsigned long _bss; /* start address for the .bss section */
extern unsigned long _ebss; /* end address for the .bss section */
extern unsigned long _estack; /* init value for the stack pointer */
extern unsigned long _app;
extern unsigned long _region_start_dtcmram;
extern unsigned long _region_end_dtcmram;
extern unsigned long _region_start_ram_d1;
extern unsigned long _region_end_ram_d1;
extern unsigned long _region_start_ram_d2;
extern unsigned long _region_end_ram_d2;
extern unsigned long _region_start_ram_d3;
extern unsigned long _region_end_ram_d3;
extern unsigned long _region_start_bkpram;
extern unsigned long _region_end_bkpram;
extern unsigned long _region_start_itcmram;
extern unsigned long _region_end_itcmram;
extern const struct boot_func_s boot_func;
void SysTickHandler(void);
void USART3_IRQHandler(void);
void FDCAN1_IT0_IRQHandler(void);
int main(void);
void _start(void) __attribute__((noreturn));

__attribute__ ((section(".isr_vector")))
void (* const __interrupt_vector_cortex_m[])(void) = {
		(void(*)(void))&_estack,
		_start,
		[VECT_IDX(SysTick_IRQn)] = SysTickHandler,
		[VECT_IDX(USART3_IRQn)] = USART3_IRQHandler,
		[VECT_IDX(FDCAN1_IT0_IRQn)] = FDCAN1_IT0_IRQHandler,
		[VECT_BOOTFUNC] = (void(*)(void))&boot_func
};

static void jump_to_application(unsigned long *vtbl) __attribute__ ((noreturn));
static void jump_to_application(unsigned long *vtbl) {
	SCB->VTOR = (intptr_t)vtbl;
	asm volatile (
			"ldr sp, [%0] \n"
			"ldr pc, [%0, #4] \n" : : "r" (vtbl)
	);
	__builtin_unreachable();
}

void _start(void) {
	unsigned long *src, *dst;

	/* Needed for both BOOTKEY check and BKPSRAM initialization. */
	PWR->CR1 |= PWR_CR1_DBP; /* HAL_PWR_EnableBkUpAccess() */

	if (RTC->BKP0R == BOOTKEY) {
		RTC->BKP0R = 0;
		PWR->CR1 &= ~PWR_CR1_DBP; /* HAL_PWR_DisableBkUpAccess() */
		jump_to_application(&_app);
	}

	/* Enable FPU */
#if (__FPU_PRESENT == 1) && (__FPU_USED == 1)
	SCB->CPACR |= 0xF << 20;
#endif

	/* Enable memories that are to be initialized. */
	RCC->AHB2ENR |= RCC_AHB2ENR_SRAM1EN | RCC_AHB2ENR_SRAM2EN | RCC_AHB2ENR_SRAM3EN;
	RCC->AHB2ENR; /* Dummy read */
	RCC->AHB4ENR |= RCC_AHB4ENR_BKPRAMEN;
	RCC->AHB4ENR; /* Dummy read */

	for (dst = &_region_start_dtcmram; dst < &_region_end_dtcmram; *dst++ = 0xdeadbeef);
	for (dst = &_region_start_ram_d1; dst < &_region_end_ram_d1; *dst++ = 0xdeadbeef);
	for (dst = &_region_start_ram_d2; dst < &_region_end_ram_d2; *dst++ = 0xdeadbeef);
	for (dst = &_region_start_ram_d3; dst < &_region_end_ram_d3; *dst++ = 0xdeadbeef);
	for (dst = &_region_start_bkpram; dst < &_region_end_bkpram; *dst++ = 0xdeadbeef);
	for (dst = &_region_start_itcmram; dst < &_region_end_itcmram; *dst++ = 0xdeadbeef);

	RAMECC1_Monitor1->SR = 0;
	RAMECC1_Monitor2->SR = 0;
	RAMECC1_Monitor3->SR = 0;
	RAMECC1_Monitor4->SR = 0;
	RAMECC1_Monitor5->SR = 0;
	RAMECC2_Monitor1->SR = 0;
	RAMECC2_Monitor2->SR = 0;
	RAMECC2_Monitor3->SR = 0;
	RAMECC2_Monitor4->SR = 0;
	RAMECC2_Monitor5->SR = 0;
	RAMECC3_Monitor1->SR = 0;
	RAMECC3_Monitor2->SR = 0;

	RAMECC1_Monitor1->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC1_Monitor2->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC1_Monitor3->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC1_Monitor4->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC1_Monitor5->CR = RAMECC_CR_ECCELEN /* | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE (Not initializing ETM RAM)*/;
	RAMECC2_Monitor1->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC2_Monitor2->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC2_Monitor3->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC2_Monitor4->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC2_Monitor5->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC3_Monitor1->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;
	RAMECC3_Monitor2->CR = RAMECC_CR_ECCELEN | RAMECC_CR_ECCDEBWIE | RAMECC_CR_ECCDEIE | RAMECC_CR_ECCSEIE;

#if 0 /* Application can enable the global interrupts like this and implement an ECC fault handler. */
	RAMECC1->IER = RAMECC_IER_GECCDEBWIE | RAMECC_IER_GECCDEIE | RAMECC_IER_GECCSEIE | RAMECC_IER_GIE;
	RAMECC2->IER = RAMECC_IER_GECCDEBWIE | RAMECC_IER_GECCDEIE | RAMECC_IER_GECCSEIE | RAMECC_IER_GIE;
	RAMECC3->IER = RAMECC_IER_GECCDEBWIE | RAMECC_IER_GECCDEIE | RAMECC_IER_GECCSEIE | RAMECC_IER_GIE;
#endif

	/* Copy the data segment initializers from flash to SRAM. */
	for (src = &_idata, dst = &_data; dst < &_edata; *dst++ = *src++);

	/* Zero fill the bss segment. */
	for (dst = &_bss; dst < &_ebss; *dst++ = 0);

	/* Call the application's entry point. */
	main();

	/* Nothing to return to. */
	while (1) {
	}
}
