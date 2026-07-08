#include <stdio.h>
#include <math.h>
#include <cstdint>
#include <iostream>
#include <vector>
#include <chrono> // Added for timing functionality

float SIN_LUT[91];
float COS_LUT[91];

void init_lookup_tables() {
    for (int i = 0; i <= 90; i++) {
        float radians = i * (3.14159265f / 180.0f);
        SIN_LUT[i] = std::sin(radians);
        COS_LUT[i] = std::cos(radians);
    }
}

// Table Lookup + 1-Term Taylor Step
float get_accurate_sine(float angle) {
    int x = (int)angle;           
    float remainder = angle - x;  
    float h = remainder * (3.14159265f / 180.0f);
    
    float sin_x = SIN_LUT[x];
    float cos_x = COS_LUT[x];
    
    return sin_x + (h * cos_x);
}

// Taylor Series (Maclaurin)
uint64_t factorial(int n) {
    if (n < 0 || n > 20) return 0; 
    uint64_t result = 1;
    for (int i = 2; i <= n; ++i) {
        result *= i;
    }
    return result;
}

float get_pure_taylor_sin(float rad) {
    return rad - std::pow(rad,3)/factorial(3) + std::pow(rad,5)/factorial(5) 
               - std::pow(rad,7)/factorial(7) + std::pow(rad,9)/factorial(9) 
               - std::pow(rad,11)/factorial(11) + std::pow(rad,13)/factorial(13) 
               - std::pow(rad,15)/factorial(15);
}

float get_pure_taylor_cos(float rad) {
    return 1.0f - std::pow(rad,2)/factorial(2) + std::pow(rad,4)/factorial(4) 
                 - std::pow(rad,6)/factorial(6) + std::pow(rad,8)/factorial(8) 
                 - std::pow(rad,10)/factorial(10) + std::pow(rad,12)/factorial(12) 
                 - std::pow(rad,14)/factorial(14) + std::pow(rad,16)/factorial(16);
}


int main() {
    float target_degrees = 60.5f;
    double desired_angle_float = target_degrees * (M_PI / 180.0); 

    init_lookup_tables();
    
    const int num_iterations = 20;
    const int64_t scaling_factor = 1LL << 26; 
    std::vector<int32_t> angles_arr_int(num_iterations);
    for (int i = 0; i < num_iterations; i++) {
        angles_arr_int[i] = static_cast<int32_t>(std::atan(1.0 / std::pow(2.0, i)) * scaling_factor);
    }
    double cos_factor = 0.607252935008881;
    const int32_t int_cos_factor = static_cast<int32_t>(cos_factor * scaling_factor);
    int32_t desired_angle = static_cast<int32_t>(desired_angle_float * scaling_factor);

    const int trials = 1000000; // Benchmark iterations
    
    volatile float dummy_f1 = 0;
    volatile float dummy_f2 = 0;
    volatile int32_t dummy_i1 = 0;
    
    // Table Lookup
    auto start1 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < trials; ++i) {
        dummy_f1 = get_accurate_sine(target_degrees);
        dummy_f2 = get_accurate_sine(90.0f - target_degrees);
    }
    auto end1 = std::chrono::high_resolution_clock::now();
    float table_sine = dummy_f1;
    float table_cosine = dummy_f2;

    // Taylor Series
    auto start2 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < trials; ++i) {
        dummy_f1 = get_pure_taylor_sin(desired_angle_float);
        dummy_f2 = get_pure_taylor_cos(desired_angle_float);
    }
    auto end2 = std::chrono::high_resolution_clock::now();
    float taylor_sine = dummy_f1;
    float taylor_cosine = dummy_f2;

    // CORDIC
    double cordic_cosine = 0;
    double cordic_sine = 0;
    
    auto start3 = std::chrono::high_resolution_clock::now();
    for (int t = 0; t < trials; ++t) {
        int32_t current_angle = 0;
        int x = int_cos_factor;
        int y = 0;
        for (int i = 0; i < num_iterations; i++) {
            int prev_x = x; 
            if (current_angle <= desired_angle) {
                x = x - (y >> i);
                y = y + (prev_x >> i);
                current_angle += angles_arr_int[i];
            } else {
                x = x + (y >> i);
                y = y - (prev_x >> i);
                current_angle -= angles_arr_int[i];
            }
        }
        dummy_i1 = x + y;
        if (t == trials - 1) {
            cordic_cosine = static_cast<double>(x) / scaling_factor;
            cordic_sine = static_cast<double>(y) / scaling_factor;
        }
    }
    auto end3 = std::chrono::high_resolution_clock::now();

    // Standard Library
    auto start4 = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < trials; ++i) {
        dummy_f1 = std::sin(desired_angle_float);
        dummy_f2 = std::cos(desired_angle_float);
    }
    auto end4 = std::chrono::high_resolution_clock::now();
    float std_sine = dummy_f1;
    float std_cosine = dummy_f2;

    // Calculations & Results
    double true_cosine = std::cos(desired_angle_float);
    double true_sine = std::sin(desired_angle_float);

    auto duration1 = std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();
    auto duration2 = std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();
    auto duration3 = std::chrono::duration_cast<std::chrono::microseconds>(end3 - start3).count();
    auto duration4 = std::chrono::duration_cast<std::chrono::microseconds>(end4 - start4).count();

    std::cout << "--- PERFORMANCE COMPARISON (" << trials << " TRIALS) ---" << '\n';
    std::cout << "Method 1 (Table):     " << duration1 << " microseconds" << '\n';
    std::cout << "Method 2 (Pure Tay):  " << duration2 << " microseconds" << '\n';
    std::cout << "Method 3 (CORDIC):    " << duration3 << " microseconds" << '\n';
    std::cout << "Method 4 (std::sin):  " << duration4 << " microseconds" << '\n';
    std::cout << "--------------------------------------------------------" << '\n';
    
    std::cout << "--- ACCURACY TESTING: " << target_degrees << " DEGREES ---" << '\n';
    std::cout << "True Cosine:          " << true_cosine << '\n';
    std::cout << "Method 1 (Table):     " << table_cosine << " (Error: " << std::abs(table_cosine - true_cosine) << ")" << '\n';
    std::cout << "Method 2 (Pure Tay):  " << taylor_cosine << " (Error: " << std::abs(taylor_cosine - true_cosine) << ")" << '\n';
    std::cout << "Method 3 (CORDIC):    " << cordic_cosine << " (Error: " << std::abs(cordic_cosine - true_cosine) << ")" << '\n';
    std::cout << "Method 4 (std::cos):  " << std_cosine << " (Error: " << std::abs(std_cosine - true_cosine) << ")" << '\n';
    std::cout << "---------------------------------------" << '\n';
    std::cout << "True Sine:            " << true_sine << '\n';
    std::cout << "Method 1 (Table):     " << table_sine << " (Error: " << std::abs(table_sine - true_sine) << ")" << '\n';
    std::cout << "Method 2 (Pure Tay):  " << taylor_sine << " (Error: " << std::abs(taylor_sine - true_sine) << ")" << '\n';
    std::cout << "Method 3 (CORDIC):    " << cordic_sine << " (Error: " << std::abs(cordic_sine - true_sine) << ")" << '\n';
    std::cout << "Method 4 (std::sin):  " << std_sine << " (Error: " << std::abs(std_sine - true_sine) << ")" << '\n';

    return 0;
}