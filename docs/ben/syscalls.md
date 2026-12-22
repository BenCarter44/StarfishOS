


## For drivers:

10. Create Driver(driver_info* addr)
11. Setup (pick as poll, auto, sequential)
12. DefineTask(task_info* task) --> task_descriptor
13. RemoveTask(task_descriptor* task_descriptor)
14. Poll(result* addr)

## General - For Tasks
20. Call(envelope_headers, envelope_body)
21. Exit(status)
22. create_envelope(int num_of_pages)

## General - Threading
100.  sthread_create
101.  sthread_exit
102. sthread_join
103. sthread_self
104. sthread_private_memory_read
105. sthread_private_memory_write
106. sthread_mutex_create
107. sthread_mutex_lock
108. sthread_mutex_unlock
109. sthread_mtuex_destroy
110. sthread_cond_init
111. sthread_cond_destroy
112. sthread_cond_wait
113. sthread_cond_signal
114. sthread_cond_broadcast

----------------------------------------

Backands:
1. Linux Backend.
  - No true virtual memory. Can run drivers, but can't separate them securely.
  - Can't easily do scheduling (well... with setjmp and longjmp.)
  - No true ELF .... drivers are just functions.... I can put it on heap though!
    (and make the page executable. )
  - Executable code can't go in the virtual memory?


How can then page tables work?

- Four levels. Global! (not per process)

A page is 4KB:

    52 bits   |  12 bits








2. QEMU
  - Actual virtual memory
  - Actual scheduling
  - Will make future network-based work hard.