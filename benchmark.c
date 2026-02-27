#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include "src/blocking_queue.h"
#include "src/ptr_blocking_queue.h"

// テスト用の設定
#define NUM_ITEMS 1000000   // 100万回の送受信
#define QUEUE_CAPACITY 1024 // キューの最大容量
#define PAYLOAD_SIZE 1024   // 1要素あたりのサイズ (1KB)

// テスト用のデータ構造
typedef struct {
    int id;
    char payload[PAYLOAD_SIZE];
} test_data_t;

// 時間計測用のヘルパー関数（ミリ秒を返す）
double get_time_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

// ==========================================
// 1. 値渡し (blocking_queue.h) のテスト
// ==========================================
void* val_worker(void* arg) {
    blocking_queue_t* q = (blocking_queue_t*)arg;
    test_data_t data;
    long count = 0;

    // シャットダウンされて空になるまで取り出し続ける
    while (bq_pop(q, &data)) {
        count++;
    }
    printf("  [Value] Consumer received %ld items.\n", count);
    return NULL;
}

void test_value_queue() {
    printf("--- Testing Value Passing Queue (memcpy) ---\n");
    blocking_queue_t* q = bq_create(QUEUE_CAPACITY, sizeof(test_data_t));
    
    pthread_t worker;
    pthread_create(&worker, NULL, val_worker, q);

    test_data_t data = {0};
    
    double start_time = get_time_ms();

    // 100万回データを送信
    for (int i = 0; i < NUM_ITEMS; i++) {
        data.id = i;
        bq_push(q, &data); // ここで1KBのmemcpyが発生する
    }

    // 全て送信し終えたらシャットダウンを通知
    bq_shutdown(q);
    pthread_join(worker, NULL);

    double end_time = get_time_ms();
    printf("  [Value] Time taken: %.2f ms\n\n", end_time - start_time);

    bq_destroy(q);
}

// ==========================================
// 2. ポインタ渡し (ptr_blocking_queue.h) のテスト
// ==========================================
void* ptr_worker(void* arg) {
    ptr_blocking_queue_t* q = (ptr_blocking_queue_t*)arg;
    test_data_t* data;
    long count = 0;

    // シャットダウンされて空になるまで取り出し続ける
    while (pbq_pop(q, (void**)&data)) {
        count++;
        free(data); // 受信側で責任を持ってメモリを解放する
    }
    printf("  [Pointer] Consumer received %ld items.\n", count);
    return NULL;
}

void test_pointer_queue() {
    printf("--- Testing Pointer Passing Queue (zero-copy) ---\n");
    ptr_blocking_queue_t* q = pbq_create(QUEUE_CAPACITY);
    
    pthread_t worker;
    pthread_create(&worker, NULL, ptr_worker, q);

    double start_time = get_time_ms();

    // 100万回データを送信
    for (int i = 0; i < NUM_ITEMS; i++) {
        test_data_t* data = (test_data_t*)malloc(sizeof(test_data_t));
        data->id = i;
        pbq_push(q, data); // ポインタのみを渡す（8バイト）
    }

    // 全て送信し終えたらシャットダウンを通知
    pbq_shutdown(q);
    pthread_join(worker, NULL);

    double end_time = get_time_ms();
    printf("  [Pointer] Time taken: %.2f ms\n\n", end_time - start_time);

    pbq_destroy(q);
}

int main() {
    printf("Starting Benchmark: %d items, %d bytes/item\n\n", NUM_ITEMS, (int)sizeof(test_data_t));
    
    test_value_queue();
    test_pointer_queue();
    
    printf("Benchmark finished successfully.\n");
    return 0;
}