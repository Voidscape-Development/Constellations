/*
 * Checks for the palette's time-of-day drift (src/palette-math.h), which needs
 * no libobs.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "palette-math.h"

static int failures;

#define CHECK(cond, ...)                              \
	do {                                          \
		if (!(cond)) {                        \
			failures++;                   \
			fprintf(stderr, "FAIL: ");    \
			fprintf(stderr, __VA_ARGS__); \
			fputc('\n', stderr);          \
		}                                     \
	} while (0)

static void check_day_weight(void)
{
	/* a 7-19 day, one hour fades, and a day longer than twelve hours */
	CHECK(cpal_day_weight(12.0f, 7.0f, 19.0f, 1.0f) == 1.0f, "noon is not full day");
	CHECK(cpal_day_weight(0.0f, 7.0f, 19.0f, 1.0f) == 0.0f, "midnight is not full night");
	CHECK(fabsf(cpal_day_weight(7.0f, 7.0f, 19.0f, 1.0f) - 0.5f) < 1e-4f, "sunrise is not half way");
	CHECK(fabsf(cpal_day_weight(19.0f, 7.0f, 19.0f, 1.0f) - 0.5f) < 1e-4f, "sunset is not half way");
	CHECK(cpal_day_weight(18.0f, 5.0f, 21.0f, 1.0f) == 1.0f, "a long day loses its evening");
	CHECK(cpal_day_weight(3.0f, 5.0f, 21.0f, 1.0f) == 0.0f, "a long day loses its night");
	/* a night shift: day from 22 to 6, across midnight */
	CHECK(cpal_day_weight(1.0f, 22.0f, 6.0f, 1.0f) == 1.0f, "a day across midnight is dark at 1");
	CHECK(cpal_day_weight(12.0f, 22.0f, 6.0f, 1.0f) == 0.0f, "a day across midnight is light at noon");

	/* continuous and within 0..1 round the clock */
	float prev = cpal_day_weight(0.0f, 7.0f, 19.0f, 1.5f);
	for (int i = 1; i <= 24 * 600; ++i) {
		float w = cpal_day_weight((float)i / 600.0f, 7.0f, 19.0f, 1.5f);
		CHECK(w >= 0.0f && w <= 1.0f, "weight %f out of range", w);
		CHECK(fabsf(w - prev) < 0.01f, "weight jumps at %.3f h", (float)i / 600.0f);
		prev = w;
	}

	CHECK(cpal_mix(0xFF000000, 0xFFFFFFFF, 0.0f) == 0xFF000000, "mix at 0 is not the first color");
	CHECK(cpal_mix(0xFF000000, 0xFFFFFFFF, 1.0f) == 0xFFFFFFFF, "mix at 1 is not the second color");
	CHECK(cpal_mix(0xFF000000, 0xFF0000FF, 0.5f) == 0xFF000080, "mix is not channel by channel");
}

int main(void)
{
	check_day_weight();
	if (failures)
		fprintf(stderr, "%d failures\n", failures);
	return failures ? 1 : 0;
}
