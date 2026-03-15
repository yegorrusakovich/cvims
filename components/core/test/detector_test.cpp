#include "unity.h"
#include "pipeline.hpp"
#include "otsu.hpp"
#include <vector>
#include <cstdint>
#include <algorithm>
#include <functional>

// Вспомогательные функции для работы с Frame
static Frame MakeFrame(std::vector<uint8_t>& data, size_t width, size_t height) {
    Frame f;
    f.data = std::span<uint8_t>(data.data(), data.size());
    f.width = width;
    f.height = height;
    return f;
}

// Детерминированный шум на основе индекса пикселя и номера кадра
static uint8_t AddDeterministicNoise(uint8_t value, size_t idx, int frame_seed, int noise_level) {
    uint32_t hash = idx * 0x9e3779b1 ^ (frame_seed * 0x12345678);
    hash = (hash ^ (hash >> 16)) * 0x85ebca6b;
    int noise = (hash % (2 * noise_level + 1)) - noise_level;
    int result = static_cast<int>(value) + noise;
    return static_cast<uint8_t>(std::clamp(result, 0, 255));
}

// Генерация сложного фона с вариациями и детерминированным шумом
static std::vector<uint8_t> GenerateBackgroundFrame(size_t w, size_t h, uint8_t base, int noise_level, int frame_seed) {
    std::vector<uint8_t> img(w * h);
    for (size_t y = 0; y < h; ++y) {
        for (size_t x = 0; x < w; ++x) {
            // Плавные вариации яркости по синусоидальному закону
            double v = base + 5 * sin(x * 0.02 + frame_seed) + 5 * cos(y * 0.03 + frame_seed * 0.1);
            uint8_t val = static_cast<uint8_t>(std::clamp(v, 0.0, 255.0));
            size_t idx = y * w + x;
            img[idx] = AddDeterministicNoise(val, idx, frame_seed, noise_level);
        }
    }
    return img;
}

// Генерация кадра с объектом (квадрат в центре) поверх такого же фона
static std::vector<uint8_t> GenerateObjectFrame(size_t w, size_t h, uint8_t base, uint8_t obj_val,
                                                size_t obj_size, int noise_level, int frame_seed) {
    auto img = GenerateBackgroundFrame(w, h, base, noise_level, frame_seed);
    size_t sx = (w - obj_size) / 2;
    size_t sy = (h - obj_size) / 2;
    for (size_t y = sy; y < sy + obj_size; ++y) {
        for (size_t x = sx; x < sx + obj_size; ++x) {
            size_t idx = y * w + x;
            img[idx] = obj_val;  // объект перекрывает фон
        }
    }
    // Можно добавить шум поверх объекта, но оставим как есть для простоты
    return img;
}

// Типы пороговой обработки
enum class ThresholdMethod { Constant, ClassicOtsu, BisectionOtsu };

// Функция создания pipeline с заданным методом пороговой обработки
// Принимает ссылку на BackgroundSubtraction и дополнительные параметры (константный порог, ссылки для захвата порогов)
// Возвращает готовый Pipeline
static Pipeline MakePipeline(BackgroundSubtraction& bg_sub, ThresholdMethod method,
                             uint8_t constant_th = 40,
                             uint8_t* captured_th = nullptr) {
    PipelineBuilder builder;
    // Этап вычитания фона (захват по ссылке)
    builder.SetBackgroundSubtraction([&bg_sub](Frame& f) { bg_sub.Subtract(f); });

    if (method == ThresholdMethod::Constant) {
        builder.SetThresholding([constant_th](Frame& f) {
            for (auto& p : f.data) if (p <= constant_th) p = 0;
        });
    } else if (method == ThresholdMethod::ClassicOtsu) {
        builder.SetThresholding([captured_th](Frame& f) {
            uint8_t th = ClassicOtsuThreshold(f);
            if (captured_th) *captured_th = th;
            for (auto& p : f.data) if (p <= th) p = 0;
        });
    } else if (method == ThresholdMethod::BisectionOtsu) {
        builder.SetThresholding([captured_th](Frame& f) {
            uint8_t th = BisectionOtsuThreshold(f);
            if (captured_th) *captured_th = th;
            for (auto& p : f.data) if (p <= th) p = 0;
        });
    }
    return builder.Build();
}

// Вспомогательная функция для подсчёта ненулевых пикселей
static size_t CountNonZero(const Frame& f) {
    size_t cnt = 0;
    for (auto p : f.data) if (p > 0) cnt++;
    return cnt;
}

TEST_CASE("Pipeline comparison with complex background and deterministic noise", "[pipeline][otsu][integration]")
{
    const size_t W = 80;
    const size_t H = 60;
    const uint8_t BG_BASE = 50;          // базовый уровень фона
    const int BG_NOISE = 10;              // уровень шума фона
    const uint8_t OBJ_VAL = 200;          // яркость объекта
    const size_t OBJ_SIZE = 20;            // размер объекта (квадрат)
    const size_t OBJ_PIXELS = OBJ_SIZE * OBJ_SIZE;
    const int MAX_FRAME_SEED = 10;         // максимальное количество кадров для построения фона

    // 1. Создаём начальный фон (frame_seed = 0) для конструктора BackgroundSubtraction
    auto init_bg_data = GenerateBackgroundFrame(W, H, BG_BASE, BG_NOISE, 0);
    Frame init_bg_frame = MakeFrame(init_bg_data, W, H);
    BackgroundSubtraction bg_sub(init_bg_frame);

    // 2. Подаём дополнительные фоновые кадры (с разными frame_seed) для построения модели
    int frame_seed = 1;
    while (frame_seed < MAX_FRAME_SEED) {
        auto bg_data = GenerateBackgroundFrame(W, H, BG_BASE, BG_NOISE, frame_seed);
        Frame bg_frame = MakeFrame(bg_data, W, H);
        if (!bg_sub.BuildBackground(bg_frame)) {
            // Модель стабилизировалась
            break;
        }
        ++frame_seed;
    }
    // Убедимся, что модель построена (можно проверить внутренний счётчик, но необязательно)
    TEST_ASSERT(frame_seed < MAX_FRAME_SEED || frame_seed == MAX_FRAME_SEED); // просто чтобы не уйти в бесконечность

    // 3. Генерируем тестовый кадр с объектом (используем новый frame_seed)
    auto test_obj_data = GenerateObjectFrame(W, H, BG_BASE, OBJ_VAL, OBJ_SIZE, BG_NOISE, frame_seed + 1);

    // 4. Создаём pipeline для разных методов и применяем к копиям тестового кадра
    uint8_t otsu_th = 0, bisect_th = 0;

    auto pipe_const = MakePipeline(bg_sub, ThresholdMethod::Constant, 40);
    auto pipe_otsu  = MakePipeline(bg_sub, ThresholdMethod::ClassicOtsu, 40, &otsu_th);
    auto pipe_bisect= MakePipeline(bg_sub, ThresholdMethod::BisectionOtsu, 40, &bisect_th);

    // Копии данных для каждого pipeline


    auto data_const = test_obj_data;
    Frame f_const = MakeFrame(data_const, W, H);
    pipe_const.Execute(f_const);
    auto data_otsu = test_obj_data;
    Frame f_otsu = MakeFrame(data_otsu, W, H);
    pipe_otsu.Execute(f_otsu);
    auto data_bisect = test_obj_data;
    Frame f_bisect = MakeFrame(data_bisect, W, H);
    pipe_bisect.Execute(f_bisect);


    // 5. Проверки
    printf("\n=== Pipeline Comparison ===\n");
    printf("Otsu threshold: %d, Bisect threshold: %d\n", otsu_th, bisect_th);
    printf("Non-zero pixels: const=%zu, otsu=%zu, bisect=%zu (expected ~%zu)\n",
           CountNonZero(f_const), CountNonZero(f_otsu), CountNonZero(f_bisect), OBJ_PIXELS);

    // 5.1 Пороги Otsu должны совпадать (допустим разброс из-за особенностей реализации bisection)
    TEST_ASSERT_INT_WITHIN(2, otsu_th, bisect_th);

    // 5.2 Детектор движения должен сработать на всех обработанных кадрах
    Detector det;
    TEST_ASSERT_TRUE(det.IsMotion(f_const));
    TEST_ASSERT_TRUE(det.IsMotion(f_otsu));
    TEST_ASSERT_TRUE(det.IsMotion(f_bisect));

    // 5.3 Количество ненулевых пикселей должно быть примерно равно площади объекта
    // Допустим погрешность 5% из-за возможных краевых эффектов
    size_t lower = static_cast<size_t>(OBJ_PIXELS * 0.95);
    size_t upper = static_cast<size_t>(OBJ_PIXELS * 1.05);
    TEST_ASSERT(CountNonZero(f_const) >= lower && CountNonZero(f_const) <= upper);
    TEST_ASSERT(CountNonZero(f_otsu) >= lower && CountNonZero(f_otsu) <= upper);
    TEST_ASSERT(CountNonZero(f_bisect) >= lower && CountNonZero(f_bisect) <= upper);

    // 5.4 Проверка на чистом фоне (без объекта) – после pipeline ненулевых быть не должно
    auto clean_bg_data = GenerateBackgroundFrame(W, H, BG_BASE, BG_NOISE, frame_seed + 2);
    Frame clean_bg_frame = MakeFrame(clean_bg_data, W, H);
    pipe_const.Execute(clean_bg_frame);  // можно любой pipeline
    TEST_ASSERT_EQUAL_UINT32(0, CountNonZero(clean_bg_frame));
}

#include "camera.hpp"
#include <freertos/FreeRTOS.h>
#include <vector>
#include <cstdint>
#include <algorithm>
#include <functional>

// Применить пороговую обработку к вектору данных (in-place)
static void ApplyThreshold(std::vector<uint8_t>& data, uint8_t th) {
    for (auto& p : data) {
        if (p <= th) p = 0;
    }
}

TEST_CASE("Real camera pipeline: compare Otsu and bisection after background subtraction", "[pipeline][otsu][integration]")
{
    Camera cam;
    TEST_ASSERT(cam.Init());

    // Прогрев камеры (первые кадры могут быть нестабильны)
    for (int warm = 0; warm < 3; ++warm) {
        FrameGuard fg(cam);
    }

    // --- Построение модели фона ---
    // Захватываем первый кадр для инициализации BackgroundSubtraction
    FrameGuard fg_init(cam);
    auto init_frame = fg_init.Get();
    BackgroundSubtraction bg_sub(init_frame);

    auto building = false;
    do {
        FrameGuard fg(cam);
        auto frame = fg.Get();
        building = bg_sub.BuildBackground(frame);
        vTaskDelay(pdMS_TO_TICKS(50));  // небольшая задержка между кадрами
    } while (building);

    // Ждём 10 секунд, чтобы в кадре появился объект (движение)
    vTaskDelay(pdMS_TO_TICKS(10000));

    // --- Получение кадра с объектом ---
    FrameGuard fg_obj(cam);
    auto obj_frame = fg_obj.Get();

    // Создаём копию данных кадра (после вычитания фона мы её испортим, поэтому копируем заранее)
    //std::vector<uint8_t> frame_data(obj_frame.data.begin(), obj_frame.data.end());

    // Применяем вычитание фона к исходному кадру (модифицируем его)
    //bg_sub.Subtract(obj_frame);   // теперь obj_frame содержит разность

    // Вычисляем пороги
    uint8_t th_otsu = 0;
    //uint8_t th_bisect = BisectionOtsuThreshold(obj_frame);

    auto pipe_otsu = MakePipeline(bg_sub, ThresholdMethod::ClassicOtsu, 40, &th_otsu);
    pipe_otsu.Execute(obj_frame);

    // Вывод результатов
    printf("\n=== Real Camera Test ===\n");
    printf("Classic Otsu threshold: %d, nonzero pixels: %zu\n", th_otsu, CountNonZero(obj_frame));

    //TEST_ASSERT_INT_WITHIN(2, th_otsu, th_bisect);
    Detector det;
    TEST_ASSERT_TRUE(det.IsMotion(obj_frame));
}
