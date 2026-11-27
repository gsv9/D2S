
#include "xil_printf.h"
#include "xil_io.h"
#include "xil_types.h"
#include "xtime_l.h"

#define GPIO_BASE_ADDR    0x41200000U
#define GPIO_DATA_OFFSET  0x00U

#define NUM_TESTS         15
#define NUM_TRAIN         16
#define MAX_K             5

// --------------------------------------------------
// Training dataset
// --------------------------------------------------

typedef struct {
    u8 x;
    u8 y;
    u8 class_label;
} TrainingPoint;

static TrainingPoint training_data[NUM_TRAIN] = {
    {10, 20, 0},
    {15, 25, 1},
    {30, 35, 0},
    {40, 10, 1},
    {5,   8, 0},
    {12, 18, 1},
    {22, 14, 0},
    {17,  9, 1},
    {50, 60, 0},
    {55, 65, 1},
    {70, 75, 0},
    {80, 85, 1},
    {90, 95, 0},
    {33, 44, 1},
    {66, 77, 0},
    {99, 11, 1}
};

// --------------------------------------------------
// Test dataset
// --------------------------------------------------

typedef struct {
    int x;
    int y;
    int k;
} TestCase;

static TestCase tests[NUM_TESTS] = {
    {8,  15, 3},
    {12, 22, 3},
    {18, 10, 5},
    {25, 30, 3},
    {35, 40, 5},
    {45, 20, 3},
    {50, 55, 5},
    {60, 65, 3},
    {70, 80, 5},
    {85, 90, 3},
    {95, 85, 5},
    {33, 42, 3},
    {66, 75, 5},
    {20, 12, 3},
    {40, 15, 5}
};

// --------------------------------------------------
// Absolute difference
// --------------------------------------------------

static u32 abs_diff(int a, int b)
{
    return (a >= b) ? (u32)(a - b) : (u32)(b - a);
}

// --------------------------------------------------
// PS-only KNN algorithm
// Manhattan distance + K nearest neighbours
// --------------------------------------------------

static int ps_knn(int x, int y, int k)
{
    u32 best_dist[MAX_K];
    u8 best_class[MAX_K];

    u32 distance;
    int i, j, pos;

    int class0_count = 0;
    int class1_count = 0;

    if (k < 1 || k > MAX_K)
        return -1;

    // Initialize nearest-neighbour arrays

    for (i = 0; i < k; i++) {
        best_dist[i] = 0xFFFFFFFFU;
        best_class[i] = 0;
    }

    // Calculate Manhattan distances
    // and retain the K nearest neighbours

    for (i = 0; i < NUM_TRAIN; i++) {

        distance =
            abs_diff(x, training_data[i].x) +
            abs_diff(y, training_data[i].y);

        for (pos = 0; pos < k; pos++) {

            if (distance < best_dist[pos]) {

                // Shift existing entries

                for (j = k - 1; j > pos; j--) {
                    best_dist[j] = best_dist[j - 1];
                    best_class[j] = best_class[j - 1];
                }

                // Insert new nearest neighbour

                best_dist[pos] = distance;
                best_class[pos] =
                    training_data[i].class_label;

                break;
            }
        }
    }

    // --------------------------------------------------
    // Majority voting
    // --------------------------------------------------

    for (i = 0; i < k; i++) {

        if (best_class[i] == 0)
            class0_count++;
        else
            class1_count++;
    }

    // Class 1 wins only when it has a majority.
    // A tie is classified as Class 0.

    if (class1_count > class0_count)
        return 1;

    return 0;
}

// --------------------------------------------------
// Main program
// --------------------------------------------------

int main(void)
{
    int t;
    int x, y, k;
    int result;

    u32 led_value;
    u64 start_time, end_time;
    u64 elapsed_ticks;
    u64 elapsed_ns;

    xil_printf("\r\n");
    xil_printf("====================================\r\n");
    xil_printf("       PS-ONLY KNN IMPLEMENTATION   \r\n");
    xil_printf("====================================\r\n");

    xil_printf("Training samples = %d\r\n", NUM_TRAIN);
    xil_printf("Test cases       = %d\r\n\r\n", NUM_TESTS);

    // Clear LEDs

    Xil_Out32(GPIO_BASE_ADDR + GPIO_DATA_OFFSET, 0x00U);

    // --------------------------------------------------
    // Execute all test cases
    // --------------------------------------------------

    for (t = 0; t < NUM_TESTS; t++) {

        x = tests[t].x;
        y = tests[t].y;
        k = tests[t].k;

        // Start timing

        XTime_GetTime(&start_time);

        // Execute KNN entirely on ARM processor

        result = ps_knn(x, y, k);

        // Stop timing

        XTime_GetTime(&end_time);

        if (result < 0) {

            xil_printf("Test %d: Invalid K value\r\n", t + 1);

            Xil_Out32(GPIO_BASE_ADDR + GPIO_DATA_OFFSET,
                      0x04U);

            continue;
        }

        // Calculate elapsed time

        elapsed_ticks = end_time - start_time;

        elapsed_ns =
            (elapsed_ticks * 1000000000ULL) /
            COUNTS_PER_SECOND;

        // LED0 = Classification result
        // LED1 = Processing complete

        led_value =
            ((u32)(result & 0x1U)) | (1U << 1);

        Xil_Out32(GPIO_BASE_ADDR + GPIO_DATA_OFFSET,
                  led_value);

        // --------------------------------------------------
        // Print results
        // --------------------------------------------------

        xil_printf("Test %d -> x=%d y=%d k=%d\r\n",
                   t + 1, x, y, k);

        xil_printf("KNN Result        = %d\r\n",
                   result);

        xil_printf("Execution Time    = %d ns\r\n",
                   (u32)elapsed_ns);

        xil_printf("Execution Ticks   = %d\r\n",
                   (u32)elapsed_ticks);

        xil_printf("LED value written = 0x%08x\r\n\r\n",
                   led_value);
    }

    xil_printf("====================================\r\n");
    xil_printf("       PS-ONLY BENCHMARK COMPLETE  \r\n");
    xil_printf("====================================\r\n");

    while (1);

    return 0;
}
