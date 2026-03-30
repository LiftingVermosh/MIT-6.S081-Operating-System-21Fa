	.text

	/*
         * save the old thread's registers,
         * restore the new thread's registers.
         */

	.globl thread_switch
thread_switch:
	/**
	 * thread_switch(
	 * struct thread *old_thread, 
	 * struct thread *new_thread
	 * )
	 */
	// Save old thread's callee-saved registers
    sd ra, 0(a0)    // Save ra (return address)
    sd sp, 8(a0)    // Save sp (stack pointer)
    sd s0, 16(a0)   // Save s0
    sd s1, 24(a0)   // Save s1
    sd s2, 32(a0)   // Save s2
    sd s3, 40(a0)   // Save s3
    sd s4, 48(a0)   // Save s4
    sd s5, 56(a0)   // Save s5
    sd s6, 64(a0)   // Save s6
    sd s7, 72(a0)   // Save s7
    sd s8, 80(a0)   // Save s8
    sd s9, 88(a0)   // Save s9
    sd s10, 96(a0)  // Save s10
    sd s11, 104(a0) // Save s11
    // Restore new thread's callee-saved registers
    ld ra, 0(a1)    // Load ra
    ld sp, 8(a1)    // Load sp
    ld s0, 16(a1)   // Load s0
    ld s1, 24(a1)   // Load s1
    ld s2, 32(a1)   // Load s2
    ld s3, 40(a1)   // Load s3
    ld s4, 48(a1)   // Load s4
    ld s5, 56(a1)   // Load s5
    ld s6, 64(a1)   // Load s6
    ld s7, 72(a1)   // Load s7
    ld s8, 80(a1)   // Load s8
    ld s9, 88(a1)   // Load s9
    ld s10, 96(a1)  // Load s10
    ld s11, 104(a1) // Load s11

	ret    /* return to ra */
