#ifndef BLOCKING_QUEUE_H
#define BLOCKING_QUEUE_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    void* buffer;         // 動的に確保されるデータバッファ
    size_t capacity;      // キューの最大要素数
    size_t item_size;     // 1要素あたりのバイト数
    
    size_t head;          // 書き込み位置
    size_t tail;          // 読み込み位置
    size_t count;         // 現在の要素数

    bool is_shutdown;     // 終了フラグ

    pthread_mutex_t mutex;
    pthread_cond_t cond_not_empty;
    pthread_cond_t cond_not_full;
} blocking_queue_t;

// キューの生成（内部でメモリ確保）
static inline blocking_queue_t* bq_create(size_t capacity, size_t item_size) {
    blocking_queue_t* q = (blocking_queue_t*)malloc(sizeof(blocking_queue_t));
    if (!q) return NULL;

    q->buffer = malloc(capacity * item_size);
    if (!q->buffer) {
        free(q);
        return NULL;
    }

    q->capacity = capacity;
    q->item_size = item_size;
    q->head = 0;
    q->tail = 0;
    q->count = 0;
    q->is_shutdown = false;

    pthread_mutex_init(&q->mutex, NULL);
    pthread_cond_init(&q->cond_not_empty, NULL);
    pthread_cond_init(&q->cond_not_full, NULL);

    return q;
}

// キューの破棄（メモリ解放）
static inline void bq_destroy(blocking_queue_t* q) {
    if (!q) return;
    pthread_mutex_destroy(&q->mutex);
    pthread_cond_destroy(&q->cond_not_empty);
    pthread_cond_destroy(&q->cond_not_full);
    free(q->buffer);
    free(q);
}

// シャットダウン（待機中のスレッドをすべて強制起床させる）
static inline void bq_shutdown(blocking_queue_t* q) {
    pthread_mutex_lock(&q->mutex);
    q->is_shutdown = true;
    // ブロックされている全スレッドを起こす
    pthread_cond_broadcast(&q->cond_not_empty);
    pthread_cond_broadcast(&q->cond_not_full);
    pthread_mutex_unlock(&q->mutex);
}

// エンキュー（メインスレッド等から呼び出し）
// 戻り値: 成功時は true、シャットダウン時は false
static inline bool bq_push(blocking_queue_t* q, const void* item) {
    pthread_mutex_lock(&q->mutex);

    // 満杯の場合は待機（シャットダウンされたらループを抜ける）
    while (q->count == q->capacity && !q->is_shutdown) {
        pthread_cond_wait(&q->cond_not_full, &q->mutex);
    }

    if (q->is_shutdown) {
        pthread_mutex_unlock(&q->mutex);
        return false;
    }

    // 指定サイズのデータをバッファにコピー
    void* dest = (char*)q->buffer + (q->head * q->item_size);
    memcpy(dest, item, q->item_size);

    q->head = (q->head + 1) % q->capacity;
    q->count++;

    pthread_cond_signal(&q->cond_not_empty);
    pthread_mutex_unlock(&q->mutex);
    return true;
}

// デキュー（ワーカースレッドから呼び出し）
// 戻り値: 成功時は true、シャットダウン＆空の場合は false
static inline bool bq_pop(blocking_queue_t* q, void* out_item) {
    pthread_mutex_lock(&q->mutex);

    // 空の場合は待機（シャットダウンされたらループを抜ける）
    while (q->count == 0 && !q->is_shutdown) {
        pthread_cond_wait(&q->cond_not_empty, &q->mutex);
    }

    // シャットダウンされていて、かつ残りのデータが無い場合のみ終了を通知
    if (q->count == 0 && q->is_shutdown) {
        pthread_mutex_unlock(&q->mutex);
        return false;
    }

    // バッファからデータを取り出す
    void* src = (char*)q->buffer + (q->tail * q->item_size);
    memcpy(out_item, src, q->item_size);

    q->tail = (q->tail + 1) % q->capacity;
    q->count--;

    pthread_cond_signal(&q->cond_not_full);
    pthread_mutex_unlock(&q->mutex);
    return true;
}

#endif // BLOCKING_QUEUE_H
