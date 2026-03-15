#include "otsu.hpp"

#include <esp_timer.h>
#include <unity.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "camera.hpp"
#include <freertos/FreeRTOS.h>

// Вспомогательная функция для создания Frame из вектора
static Frame CreateFrame(std::vector<std::uint8_t> & data, size_t width, size_t height) {
    Frame frame;
    frame.data = std::span<uint8_t>(data.data(), data.size());
    frame.width = width;
    frame.height = height;
    return frame;
}

// Детерминированный шум на основе позиции
static uint8_t AddDeterministicNoise(uint8_t value, size_t index, int noise_level) {
    // Используем простую хеш-функцию от индекса для генерации "шума"
    uint32_t hash = index * 0x9e3779b1;
    hash = (hash ^ (hash >> 16)) * 0x85ebca6b;
    int noise = (hash % (2 * noise_level + 1)) - noise_level;
    
    int result = static_cast<int>(value) + noise;
    return static_cast<uint8_t>(std::clamp(result, 0, 255));
}

// Тест 1: Базовый тест с квадратом в центре и константным шумом
TEST_CASE("Otsu with center square and deterministic noise", "[otsu][bisect]")
{
    const size_t width = 320;
    const size_t height = 240;
    const size_t total_pixels = width * height;
    
    const uint8_t bg_intensity = 50;
    const uint8_t fg_intensity = 200;
    const size_t square_size = 80;
    const int noise_level = 10;
    
    std::vector<uint8_t> image_data(total_pixels);
    
    // Заполняем фоном
    std::fill(image_data.begin(), image_data.end(), bg_intensity);
    
    // Рисуем квадрат в центре
    size_t start_x = (width - square_size) / 2;
    size_t start_y = (height - square_size) / 2;
    size_t end_x = start_x + square_size;
    size_t end_y = start_y + square_size;
    
    for (size_t y = start_y; y < end_y; ++y) {
        for (size_t x = start_x; x < end_x; ++x) {
            image_data[y * width + x] = fg_intensity;
        }
    }
    
    // Добавляем детерминированный шум
    for (size_t i = 0; i < total_pixels; ++i) {
        image_data[i] = AddDeterministicNoise(image_data[i], i, noise_level);
    }
    
    Frame frame = CreateFrame(image_data, width, height);
    uint8_t threshold = BisectionOtsuThreshold(frame);
    
    printf("\n=== Test 1: Center Square with Deterministic Noise ===\n");
    printf("Background: %d, Foreground: %d, Square: %zux%zu\n", 
           bg_intensity, fg_intensity, square_size, square_size);
    printf("Noise level: ±%d (deterministic)\n", noise_level);
    printf("Otsu threshold: %d\n", threshold);
    
    // Проверяем, что порог находится между фоном и объектом
    TEST_ASSERT(threshold > bg_intensity);
    TEST_ASSERT(threshold < fg_intensity);
}

TEST_CASE("Otsu with center square and deterministic noise", "[otsu][classic]")
{
    const size_t width = 320;
    const size_t height = 240;
    const size_t total_pixels = width * height;
    
    const uint8_t bg_intensity = 50;
    const uint8_t fg_intensity = 200;
    const size_t square_size = 80;
    const int noise_level = 10;
    
    std::vector<uint8_t> image_data(total_pixels);
    
    // Заполняем фоном
    std::fill(image_data.begin(), image_data.end(), bg_intensity);
    
    // Рисуем квадрат в центре
    size_t start_x = (width - square_size) / 2;
    size_t start_y = (height - square_size) / 2;
    size_t end_x = start_x + square_size;
    size_t end_y = start_y + square_size;
    
    for (size_t y = start_y; y < end_y; ++y) {
        for (size_t x = start_x; x < end_x; ++x) {
            image_data[y * width + x] = fg_intensity;
        }
    }
    
    // Добавляем детерминированный шум
    for (size_t i = 0; i < total_pixels; ++i) {
        image_data[i] = AddDeterministicNoise(image_data[i], i, noise_level);
    }
    
    Frame frame = CreateFrame(image_data, width, height);
    uint8_t threshold = ClassicOtsuThreshold(frame);
    
    printf("\n=== Test 1: Center Square with Deterministic Noise ===\n");
    printf("Background: %d, Foreground: %d, Square: %zux%zu\n", 
           bg_intensity, fg_intensity, square_size, square_size);
    printf("Noise level: ±%d (deterministic)\n", noise_level);
    printf("Otsu threshold: %d\n", threshold);
    
    // Проверяем, что порог находится между фоном и объектом
    TEST_ASSERT(threshold > bg_intensity);
    TEST_ASSERT(threshold < fg_intensity);
}

// Тест 2: Разные уровни шума для проверки стабильности
TEST_CASE("Otsu with different noise levels", "[otsu][bisect][noise]")
{
    const size_t width = 320;
    const size_t height = 240;
    const size_t total_pixels = width * height;
    
    const uint8_t bg_intensity = 50;
    const uint8_t fg_intensity = 200;
    const size_t square_size = 80;
    
    std::vector<int> noise_levels = {0, 5, 10, 15, 20};
    std::vector<uint8_t> thresholds;
    
    printf("\n=== Test 2: Stability Across Noise Levels ===\n");
    
    for (int noise_level : noise_levels) {
        std::vector<uint8_t> image_data(total_pixels, bg_intensity);
        
        // Рисуем квадрат
        size_t start_x = (width - square_size) / 2;
        size_t start_y = (height - square_size) / 2;
        size_t end_x = start_x + square_size;
        size_t end_y = start_y + square_size;
        
        for (size_t y = start_y; y < end_y; ++y) {
            for (size_t x = start_x; x < end_x; ++x) {
                image_data[y * width + x] = fg_intensity;
            }
        }
        
        // Добавляем детерминированный шум
        for (size_t i = 0; i < total_pixels; ++i) {
            image_data[i] = AddDeterministicNoise(image_data[i], i, noise_level);
        }
        
        Frame frame = CreateFrame(image_data, width, height);
        uint8_t threshold = BisectionOtsuThreshold(frame);
        thresholds.push_back(threshold);
        
        printf("Noise ±%d: threshold = %d\n", noise_level, threshold);
    }
    
    // Проверяем монотонность или разумные изменения
    for (size_t i = 1; i < thresholds.size(); ++i) {
        int diff = abs(thresholds[i] - thresholds[i-1]);
        TEST_ASSERT(diff <= 10); // порог не должен сильно скакать
    }
}

// Тест 2: Разные уровни шума для проверки стабильности
TEST_CASE("Otsu classic with different noise levels", "[otsu][classic][noise]")
{
    const size_t width = 320;
    const size_t height = 240;
    const size_t total_pixels = width * height;
    
    const uint8_t bg_intensity = 50;
    const uint8_t fg_intensity = 200;
    const size_t square_size = 80;
    
    std::vector<int> noise_levels = {0, 5, 10, 15, 20};
    std::vector<uint8_t> thresholds;
    
    printf("\n=== Test 2: Stability Across Noise Levels ===\n");
    
    for (int noise_level : noise_levels) {
        std::vector<uint8_t> image_data(total_pixels, bg_intensity);
        
        // Рисуем квадрат
        size_t start_x = (width - square_size) / 2;
        size_t start_y = (height - square_size) / 2;
        size_t end_x = start_x + square_size;
        size_t end_y = start_y + square_size;
        
        for (size_t y = start_y; y < end_y; ++y) {
            for (size_t x = start_x; x < end_x; ++x) {
                image_data[y * width + x] = fg_intensity;
            }
        }
        
        // Добавляем детерминированный шум
        for (size_t i = 0; i < total_pixels; ++i) {
            image_data[i] = AddDeterministicNoise(image_data[i], i, noise_level);
        }
        
        Frame frame = CreateFrame(image_data, width, height);
        uint8_t threshold = ClassicOtsuThreshold(frame);
        thresholds.push_back(threshold);
        
        printf("Noise ±%d: threshold = %d\n", noise_level, threshold);
    }
    
    // Проверяем монотонность или разумные изменения
    for (size_t i = 1; i < thresholds.size(); ++i) {
        int diff = abs(thresholds[i] - thresholds[i-1]);
        TEST_ASSERT(diff <= 10); // порог не должен сильно скакать
    }
}

// Тест 3: Разные размеры объекта
TEST_CASE("Otsu with different object sizes", "[otsu][bisect][size]")
{
    const size_t width = 320;
    const size_t height = 240;
    const size_t total_pixels = width * height;
    
    const uint8_t bg_intensity = 50;
    const uint8_t fg_intensity = 200;
    const int noise_level = 5;
    
    std::vector<size_t> square_sizes = {20, 40, 80, 120, 160};
    std::vector<uint8_t> thresholds;
    
    printf("\n=== Test 3: Different Object Sizes ===\n");
    
    for (size_t square_size : square_sizes) {
        std::vector<uint8_t> image_data(total_pixels, bg_intensity);
        
        size_t start_x = (width - square_size) / 2;
        size_t start_y = (height - square_size) / 2;
        size_t end_x = start_x + square_size;
        size_t end_y = start_y + square_size;
        
        for (size_t y = start_y; y < end_y; ++y) {
            for (size_t x = start_x; x < end_x; ++x) {
                image_data[y * width + x] = fg_intensity;
            }
        }
        
        for (size_t i = 0; i < total_pixels; ++i) {
            image_data[i] = AddDeterministicNoise(image_data[i], i, noise_level);
        }
        
        Frame frame = CreateFrame(image_data, width, height);
        uint8_t threshold = BisectionOtsuThreshold(frame);
        thresholds.push_back(threshold);
        
        float object_ratio = (square_size * square_size * 100.0f) / total_pixels;
        printf("Square %zux%zu (%.1f%% of image): threshold = %d\n", 
               square_size, square_size, object_ratio, threshold);
    }
    
    // Маленький объект может давать другой порог, но не должен быть экстремальным
    for (uint8_t th : thresholds) {
        TEST_ASSERT(th > bg_intensity && th < fg_intensity);
    }
}

// Тест 3: Разные размеры объекта
TEST_CASE("Otsu classic with different object sizes", "[otsu][classic][size]")
{
    const size_t width = 320;
    const size_t height = 240;
    const size_t total_pixels = width * height;
    
    const uint8_t bg_intensity = 50;
    const uint8_t fg_intensity = 200;
    const int noise_level = 5;
    
    std::vector<size_t> square_sizes = {20, 40, 80, 120, 160};
    std::vector<uint8_t> thresholds;
    
    printf("\n=== Test 3: Different Object Sizes ===\n");
    
    for (size_t square_size : square_sizes) {
        std::vector<uint8_t> image_data(total_pixels, bg_intensity);
        
        size_t start_x = (width - square_size) / 2;
        size_t start_y = (height - square_size) / 2;
        size_t end_x = start_x + square_size;
        size_t end_y = start_y + square_size;
        
        for (size_t y = start_y; y < end_y; ++y) {
            for (size_t x = start_x; x < end_x; ++x) {
                image_data[y * width + x] = fg_intensity;
            }
        }
        
        for (size_t i = 0; i < total_pixels; ++i) {
            image_data[i] = AddDeterministicNoise(image_data[i], i, noise_level);
        }
        
        Frame frame = CreateFrame(image_data, width, height);
        uint8_t threshold = ClassicOtsuThreshold(frame);
        thresholds.push_back(threshold);
        
        float object_ratio = (square_size * square_size * 100.0f) / total_pixels;
        printf("Square %zux%zu (%.1f%% of image): threshold = %d\n", 
               square_size, square_size, object_ratio, threshold);
    }
    
    // Маленький объект может давать другой порог, но не должен быть экстремальным
    for (uint8_t th : thresholds) {
        TEST_ASSERT(th > bg_intensity && th < fg_intensity);
    }
}

// Тест 6: Сравнение с полным перебором
TEST_CASE("Otsu bisection vs full search", "[otsu][validation]")
{
    const size_t width = 320;
    const size_t height = 240;
    const size_t total_pixels = width * height;
    
    std::vector<uint8_t> image_data(total_pixels);
    
    // Генерируем несколько разных изображений
    for (int test = 0; test < 5; ++test) {
        // Разные параметры для каждого теста
        uint8_t bg = 30 + test * 10;
        uint8_t fg = 180 + test * 10;
        size_t square = 60 + test * 10;
        
        std::fill(image_data.begin(), image_data.end(), bg);
        
        size_t start = (width - square) / 2;
        for (size_t y = start; y < start + square; ++y) {
            for (size_t x = start; x < start + square; ++x) {
                image_data[y * width + x] = fg;
            }
        }
        
        for (size_t i = 0; i < total_pixels; ++i) {
            image_data[i] = AddDeterministicNoise(image_data[i], i, 5);
        }
        
        Frame frame = CreateFrame(image_data, width, height);
        uint8_t th_bisect = BisectionOtsuThreshold(frame);
        uint8_t th_full = ClassicOtsuThreshold(frame); // нужна реализация
        
        printf("Test %d: bisect=%d, full=%d, diff=%d\n", 
               test, th_bisect, th_full, abs(th_bisect - th_full));
        
        TEST_ASSERT_INT_WITHIN(5, th_full, th_bisect);
    }

}

TEST_CASE("Otsu detailed performance analysis", "[otsu][validation][real][benchmark][detailed]")
{
    Camera cam;
    TEST_ASSERT(cam.Init());

    // Прогрев
    for (int warm = 0; warm < 3; warm++) {
        FrameGuard const fg = cam;
    }

    // Большой буфер для очистки кэша (размер L2 кэша ESP32 ~ 32KB)
    const size_t CACHE_SIZE = 64 * 1024;  // 64KB для гарантии
    static std::vector<uint32_t> cache_cleaner(CACHE_SIZE / sizeof(uint32_t), 0xDEADBEEF);

    // Заполняем указателем на сам вектор для циклической зависимости
    volatile uint32_t* cleaner_ptr = cache_cleaner.data();
    for (size_t i = 0; i < cache_cleaner.size(); i++) {
        cache_cleaner[i] = reinterpret_cast<uint32_t>(&cache_cleaner[(i + 1) % cache_cleaner.size()]);
    }

    const int NUM_RUNS = 10;
    const int ITERATIONS_PER_RUN = 3;  // усредняем внутри каждого запуска

    printf("\n=== Otsu Detailed Performance Analysis ===\n");
    printf("Method      | Run | Iter | Time(us) | Threshold | Diff\n");
    printf("------------|-----|------|----------|-----------|------\n");

    for (int run = 0; run < NUM_RUNS; run++) {
        FrameGuard const fg{cam};
        auto const frame = fg.Get();

        // Classic Otsu - несколько итераций для усреднения
        uint8_t classic_th = 0;
        int64_t classic_total = 0;

        for (int iter = 0; iter < ITERATIONS_PER_RUN; iter++) {
            // Инвалидируем кэш
            volatile uint32_t* ptr = cleaner_ptr;
            for (int j = 0; j < 10; j++) {
                ptr = reinterpret_cast<uint32_t*>(*ptr);
            }

            uint64_t start = esp_timer_get_time();
            classic_th = ClassicOtsuThreshold(frame);
            uint64_t elapsed = esp_timer_get_time() - start;

            classic_total += elapsed;

            printf("Classic     | %-3d | %-4d | %-8lld | %-9d |\n",
                   run + 1, iter + 1, elapsed, classic_th);
        }

        // Инвалидация кэша между методами
        volatile uint32_t* ptr = cleaner_ptr;
        for (int j = 0; j < 20; j++) {
            ptr = reinterpret_cast<uint32_t*>(*ptr);
        }
        vTaskDelay(pdMS_TO_TICKS(5));

        // Bisection Otsu
        uint8_t bisect_th = 0;
        int64_t bisect_total = 0;

        for (int iter = 0; iter < ITERATIONS_PER_RUN; iter++) {
            // Снова инвалидируем кэш
            volatile uint32_t* ptr = cleaner_ptr;
            for (int j = 0; j < 10; j++) {
                ptr = reinterpret_cast<uint32_t*>(*ptr);
            }

            uint64_t start = esp_timer_get_time();
            bisect_th = BisectionOtsuThreshold(frame);
            uint64_t elapsed = esp_timer_get_time() - start;

            bisect_total += elapsed;

            int diff = abs(static_cast<int>(classic_th) - static_cast<int>(bisect_th));
            printf("Bisection   | %-3d | %-4d | %-8lld | %-9d | %-4d\n",
                   run + 1, iter + 1, elapsed, bisect_th, diff);
        }

        // Проверка на последней итерации
        TEST_ASSERT_INT_WITHIN(5, classic_th, bisect_th);

        printf("------------|-----|------|----------|-----------|------\n");
        printf("Classic avg: %lld us, Bisect avg: %lld us, Ratio: %.2f\n\n",
               classic_total / ITERATIONS_PER_RUN,
               bisect_total / ITERATIONS_PER_RUN,
               static_cast<float>(classic_total) / bisect_total);
    }
}

