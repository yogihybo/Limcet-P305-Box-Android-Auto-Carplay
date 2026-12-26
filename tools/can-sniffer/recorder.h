/* Shared by the recorder on the chip and the test on the PC. can_record.py has the same numbers. */
#define REC_INFO_ADDR   0x20001000UL
#define REC_RING_ADDR   0x20002000UL
#define REC_RING_FRAMES 3584u           /* 16 bytes each, up to the end of the 64 KB */
#define REC_MAGIC       0x43414E52u     /* "CANR", set once both buses are listening */

typedef struct {
    volatile uint32_t magic;
    volatile uint32_t written;          /* frames stored since the start */
    volatile uint32_t ms;               /* running time, so the PC can see it's alive */
    volatile uint32_t clock_ok;         /* 1 = crystal, 0 = internal oscillator */
    volatile uint32_t overrun[2];       /* times the chip's own buffer filled, CAN1 and CAN2 */
    volatile uint32_t esr[2];           /* error registers */
    volatile uint32_t init_failed;      /* bit 0 = CAN1, bit 1 = CAN2 */
} RecInfo;

typedef struct {
    uint32_t time_dlc;                  /* ms in bits 0-27, length in bits 28-31 */
    uint32_t id;                        /* bit 31 extended, bit 30 CAN2, bit 29 remote, rest the ID */
    uint32_t data[2];
} RecFrame;
