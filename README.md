# C Lightweight Blocking Queues

このリポジトリ（ディレクトリ）には、C言語の `pthread` を用いたスレッド間通信のための、軽量かつ低レイテンシなヘッダオンリー・ブロッキングキュー実装が含まれています。

メインスレッド（Producer）とワーカースレッド（Consumer）間でデータを安全に受け渡すことを目的としており、外部ライブラリへの依存がなく、プロジェクトへの組み込みが極めて容易です。用途に応じて2種類の実装を提供しています。

---

## 提供されるライブラリと使い分け

状況やデータサイズに合わせて、以下の2つのヘッダファイルから最適なものを選択してください。

| 特徴 | `blocking_queue.h` (値渡し版) | `ptr_blocking_queue.h` (ポインタ渡し版) |
| :--- | :--- | :--- |
| **格納されるもの** | データそのもの（`memcpy` で内部バッファにコピー） | メモリアドレス（`void*` ポインタ） |
| **メモリ管理の責任** | キュー内部で完結（ユーザー側の `malloc/free` 不要） | ユーザー側（Producerで確保、Consumerで解放） |
| **パフォーマンス** | 良好（ただしコピーのオーバーヘッドあり） | 最高（ゼロコピー、極低レイテンシ） |
| **適したユースケース**| 数十バイト程度の小さな構造体、メモリリークを確実に防ぎたい場合 | 数百バイト以上の巨大なデータ、画像、既存のメモリプールを活用する場合 |

---

## 共通のコア機能（設計の意図）

1. **ヘッダオンリー設計**: `.c` ファイルをコンパイルしてリンクする手間がなく、`#include` するだけで即座に使用可能です。
2. **安全なスリープと起床**: `pthread_mutex` と `pthread_cond` を使用しており、キューが空（または満杯）の際はスレッドが完全にスリープするため、CPUの無駄な消費（ビジーループ）がありません。
3. **安全なシャットダウン機構 (`shutdown`)**: マルチスレッドプログラミングで頻発する「終了時のハングアップ（デッドロック）」を防ぐため、待機中のスレッドを強制的に目覚めさせ、安全に `pthread_join` へ導く機能を持っています。

---

## API リファレンス

関数名のプレフィックスは、値渡し版が `bq_`、ポインタ渡し版が `pbq_` となっています。

### 1. キューの作成
* **値渡し**: `blocking_queue_t* bq_create(size_t capacity, size_t item_size);`
  * `capacity`: 最大要素数。
  * `item_size`: 1要素あたりのバイト数（例: `sizeof(my_struct)`）。
* **ポインタ渡し**: `ptr_blocking_queue_t* pbq_create(size_t capacity);`
  * `capacity`: 最大要素数。ポインタを格納するため `item_size` は不要です。

### 2. データの送信（エンキュー）
* **値渡し**: `bool bq_push(blocking_queue_t* q, const void* item);`
* **ポインタ渡し**: `bool pbq_push(ptr_blocking_queue_t* q, void* item);`
  * キューが満杯の場合は空きができるまで待機（ブロック）します。
  * シャットダウン状態になった場合は `false` を返します。

### 3. データの受信（デキュー）
* **値渡し**: `bool bq_pop(blocking_queue_t* q, void* out_item);`
* **ポインタ渡し**: `bool pbq_pop(ptr_blocking_queue_t* q, void** out_item);`
  * キューが空の場合はデータが来るまで待機（ブロック）します。
  * **戻り値**: データを受信できた場合は `true`。キューが空で、かつシャットダウン状態の場合は `false` を返します（これがスレッド終了の合図になります）。

### 4. シャットダウンと破棄
* **`bq_shutdown` / `pbq_shutdown`**: スレッドを終了させたい時に呼び出します。待機中のスレッドをすべて起こします。
* **`bq_destroy` / `pbq_destroy`**: プログラムの最後に呼び出し、キュー自体のメモリ（およびミューテックス等）を解放します。
  * **注意**: `pbq_destroy` はキュー内部に残っている「ポインタ先のメモリ」までは解放しません。破棄前に中身を取り出して `free` するか、シャットダウン前にキューが空であることを保証してください。

---

## 使用例 (Usage)

### `blocking_queue.h` (値渡し) の場合
```c
#include "blocking_queue.h"

typedef struct { int id; } task_t;

// メイン側
blocking_queue_t* q = bq_create(100, sizeof(task_t));
task_t t = { .id = 1 };
bq_push(q, &t); // 値がコピーされる

// ワーカースレッド側
task_t received;
while (bq_pop(q, &received)) {
    // received.id を処理
}

```

### `ptr_blocking_queue.h` (ポインタ渡し) の場合

```c
#include "ptr_blocking_queue.h"

typedef struct { int id; char large_data[1024]; } big_task_t;

// メイン側
ptr_blocking_queue_t* q = pbq_create(100);
big_task_t* t = malloc(sizeof(big_task_t));
t->id = 1;
pbq_push(q, t); // ポインタのみを渡す

// ワーカースレッド側
big_task_t* received;
// ポインタのポインタを渡すことに注意
while (pbq_pop(q, (void**)&received)) {
    // received->id を処理
    free(received); // 受信側で責任を持って解放する
}

```

## ベンチマーク

`benchmark.c`プログラム冒頭に設定項目があります。想定シーンに合わせて調節してください。

```c
// テスト用の設定
#define NUM_ITEMS 1000000   // 100万回の送受信
#define QUEUE_CAPACITY 1024 // キューの最大容量
#define PAYLOAD_SIZE 1024   // 1要素あたりのサイズ (1KB)
```

### ビルドと実行

```shell
gcc -O3 -pthread benchmark.c -o benchmark
./benchmark
```