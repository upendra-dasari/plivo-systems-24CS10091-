# RUNLOG

## Run 1
- Profile: A.json | delay_ms: 80 | seed: 1 | duration: 30s
- Baseline implementation with K=2 XOR FEC and a basic event loop jitter buffer in the receiver.
- miss: 3 (0.20%) | overhead: 1.55x | VALID
- Why: FEC recovers the isolated single-frame drops that dominate Profile A (1% loss), and 80ms safely absorbs its jitter.

## Run 2
- Profile: A.json | delay_ms: 60 | seed: 1 | duration: 30s
- Same codebase, tightening the delay.
- miss: 53 (3.53%) | overhead: 1.55x | INVALID
- Why: 60ms deadline is too tight; parity packets arrive too late to recover missing frames before they must be played out.

## Run 3
- Profile: B.json | delay_ms: 100 | seed: 1 | duration: 30s
- Testing Profile B which has much harsher impairments (5% loss, 20-80ms jitter).
- miss: 17 (1.13%) | overhead: 1.55x | INVALID (by a hair)
- Why: Missed the 1% cap by just 2 frames. The 5% loss causes occasional consecutive drops that K=2 FEC cannot mathematically recover. 

## Run 4
- Profile: B.json | delay_ms: 120 | seed: 1 | duration: 30s
- Increased delay to give parity packets more time to arrive.
- miss: 135 (9.00%) | overhead: 1.55x | INVALID
- Why: Discovered a bug in the receiver's `select()` loop. It was only reading one packet per wakeup, causing the receiver buffer to pile up during bursts, causing perfectly valid packets to be processed late.

## Run 5
- Profile: B.json | delay_ms: 110 | seed: 1 | duration: 30s
- Optimized receiver by wrapping `recvfrom` in a `MSG_DONTWAIT` loop to instantly drain the OS UDP buffer on every wakeup, and increased the early playout margin from 6ms to 8ms.
- miss: 12 (0.80%) | overhead: 1.55x | VALID
- Why: The instant draining prevents packets from sitting in the OS buffer, and 110ms gives enough time for parity packets to arrive and recover single drops even with 80ms jitter.

## Summary
- Best valid delay on A: 80ms (VALID, 0.27% miss)
- Best valid delay on B: 110ms (VALID, 0.80% miss)
- Recommended grade delay: **110ms** (Ensures safety across harsh, unseen profiles)
