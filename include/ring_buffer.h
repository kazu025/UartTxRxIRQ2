#pragma once
#include <cstddef>
/*
 * Simple ring buffer with explicit ISR / non-ISR APIs.
 *
 * Requirements / design:
 * - Template parameter N must be a power of two.
 * - Provide two pairs of APIs:
 *   - push / pop : for "non-ISR" context. These will NOT disable interrupts internally,
 *                  so caller should wrap in critical section if needed (UartDriver does so).
 *   - push_from_isr / pop_from_isr : for ISR context. These do NOT touch interrupts and are
 *                  safe to call from ISR if the opposite side (non-ISR) disables interrupts
 *                  while accessing the buffer.
 *
 * This design matches a typical microcontroller pattern:
 * - One side (main thread) disables interrupts when touching buffer.
 * - ISR side uses the _from_isr APIs and does not disable interrupts.
 *
 * This gives SPSC guarantees without heavy atomics.
 */
template<typename T, size_t N>
class RingBuffer {
	static_assert((N!=0) && ((N & (N-1)) == 0), "RingBuffer size N must be a power of two");
public:
    RingBuffer() noexcept : head(0), tail(0), count(0) {}

	// Non-ISR push/pop (caller should protect with save_and_disable_interrupts)
    bool push(const T& v) noexcept {
		size_t h = head;
		size_t t = tail;

        if ((h - t) >= N) return false; // Full
        buffer[h & MASK] = v;
        head = h + 1;
        return true;
    }
    bool pop(T& out) {
 		size_t h = head;
		size_t t = tail;
       if (h == t) return false; // Empty
        out = buffer[t & MASK];
        tail = t + 1;
        count--;
        return true;
    }
	// ISR-side push/pop (does not disable interrupts)
	bool push_from_isr(const T& v) noexcept {
		size_t h = head;
		size_t t = tail;

        if ((h - t) >= N) return false; // Full
        buffer[h & MASK] = v;
        head = h + 1;
        return true;
	}
    // ISR pop (does not disable interrupts)
    bool pop_from_isr(T& out) noexcept {
        size_t h = head;
        size_t t = tail;
        if (h == t) return false; // empty
        out = buffer[t & MASK];
        tail = t + 1;
        return true;
    }

	size_t size() const noexcept { return head - tail; }
    bool isEmpty() const noexcept { return head == tail; }
    bool isFull() const noexcept { return (head - tail) >= N; }
	/// capacity
	static constexpr size_t capacity() noexcept {return N;}
private:
	static constexpr size_t MASK = N - 1;	// ビットマスクで高速化
    T buffer[N];
    volatile size_t head;
    volatile size_t tail;
    volatile size_t count;
};
