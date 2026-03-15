#include <unity.h>

extern "C" void app_main(void)
{
  UNITY_BEGIN();
  unity_run_tests_by_tag("[pipeline][otsu][integration]", false);
  UNITY_END();
}

