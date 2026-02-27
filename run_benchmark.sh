#!/bin/bash

# 設定
SRC_FILE="benchmark.c"
EXEC_FILE="./benchmark"
OUTPUT_FILE="benchmark_results.txt"

echo "テスト自動化スクリプトを開始します..."
echo "結果は ${OUTPUT_FILE} に書き込まれます。"

# レポートファイルの初期化
echo "===================================================" > "$OUTPUT_FILE"
echo " キューライブラリ ベンチマーク＆テスト・レポート" >> "$OUTPUT_FILE"
echo " 実行日時: $(date)" >> "$OUTPUT_FILE"
echo "===================================================" >> "$OUTPUT_FILE"

# ---------------------------------------------------------
# 1. コンパイル (Build)
# ---------------------------------------------------------
echo -e "\n[1/3] ビルドを実行中 (gcc -O3 -pthread) ..."
echo -e "\n--- 1. ビルド結果 ---" >> "$OUTPUT_FILE"

if ! command -v gcc &> /dev/null; then
    echo "エラー: gcc コマンドが見つかりません。インストールしてください。" | tee -a "$OUTPUT_FILE"
    exit 1
fi

# エラー出力もファイルにリダイレクト
gcc -O3 -pthread "$SRC_FILE" -o "$EXEC_FILE" 2>> "$OUTPUT_FILE"

if [ $? -ne 0 ]; then
    echo "コンパイルに失敗しました。詳細は ${OUTPUT_FILE} を確認してください。"
    exit 1
fi
echo "コンパイル成功。" | tee -a "$OUTPUT_FILE"

# ---------------------------------------------------------
# 2. ベンチマーク実行 (Run)
# ---------------------------------------------------------
echo "[2/3] ベンチマークを実行中 ..."
echo -e "\n--- 2. ベンチマーク実行結果 ---" >> "$OUTPUT_FILE"

# 標準出力と標準エラー出力をファイルに追記
"$EXEC_FILE" >> "$OUTPUT_FILE" 2>&1

# ---------------------------------------------------------
# 3. メモリリークチェック (Valgrind)
# ---------------------------------------------------------
echo "[3/3] Valgrind によるメモリリーク検査を実行中 ..."
echo -e "\n--- 3. Valgrind メモリ検査結果 ---" >> "$OUTPUT_FILE"

if command -v valgrind &> /dev/null; then
    # Valgrindの出力もファイルに追記
    valgrind --leak-check=full "$EXEC_FILE" >> "$OUTPUT_FILE" 2>&1
    echo "Valgrind の検査が完了しました。"
else
    echo "警告: valgrind がインストールされていないため、メモリ検査をスキップしました。" | tee -a "$OUTPUT_FILE"
    echo "Ubuntu等の場合: sudo apt install valgrind でインストールできます。" | tee -a "$OUTPUT_FILE"
fi

echo -e "\n===================================================" >> "$OUTPUT_FILE"
echo "すべてのプロセスが完了しました！"
echo "結果は ${OUTPUT_FILE} をテキストエディタで開いて確認してください。"