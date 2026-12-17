#include <zephyr/ztest.h>

ZTEST(smoke_suite, test_harness_runs)
{
	zassert_true(true, "Ztest harness is operational");
}

ZTEST_SUITE(smoke_suite, NULL, NULL, NULL, NULL, NULL);
