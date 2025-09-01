import pandas as pd
import matplotlib.pyplot as plt
import matplotlib.ticker as mticker
import sys

def plot_cache_performance(filename="results.csv"):
    """
    C言語シミュレータが出力したCSVファイルを読み込み、
    ヒット率と実行時間のグラフを生成する。
    """
    try:
        # CSVファイルを読み込む
        data = pd.read_csv(filename)
    except FileNotFoundError:
        print(f"エラー: ファイル '{filename}' が見つかりません。")
        print("先にC言語のプログラムを実行して、結果をリダイレクトしてください。")
        print("例: ./simulator_bench > results.csv")
        sys.exit(1)

    # 日本語が利用できない環境でもエラーにならないようにフォントを設定
    try:
        plt.rcParams['font.family'] = 'IPAexGothic' # Linux
    except RuntimeError:
        try:
            plt.rcParams['font.family'] = 'Meiryo' # Windows
        except RuntimeError:
            try:
                plt.rcParams['font.family'] = 'Hiragino Sans' # Mac
            except RuntimeError:
                print("日本語フォントが見つかりませんでした。グラフは英語で表示されます。")


    # 2つのグラフを縦に並べて作成
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(10, 12))
    fig.suptitle('L1キャッシュのウェイ数と性能の関係 (総ブロック数64で固定)', fontsize=16)

    # --- グラフ1: ヒット率 ---
    ax1.plot(data['L1_Way'], data['Hit_Rate'], marker='o', linestyle='-', color='b')
    ax1.set_title('ヒット率の変化')
    ax1.set_xlabel('L1キャッシュのウェイ数 (1 = ダイレクトマップ)')
    ax1.set_ylabel('ヒット率 (%)')
    ax1.set_xscale('log', base=2) # x軸を2の対数スケールに
    ax1.set_xticks(data['L1_Way']) # x軸の目盛りをデータのウェイ数に合わせる
    ax1.get_xaxis().set_major_formatter(mticker.ScalarFormatter()) # 目盛りを通常の数値で表示
    ax1.grid(True, which="both", ls="--")
    # 各点に数値を表示
    for i, row in data.iterrows():
        ax1.text(row['L1_Way'], row['Hit_Rate'], f" {row['Hit_Rate']:.1f}%", va='bottom', ha='center')


    # --- グラフ2: 実行時間 ---
    ax2.plot(data['L1_Way'], data['Execution_Time_ms'], marker='s', linestyle='-', color='r')
    ax2.set_title('実行時間の変化')
    ax2.set_xlabel('L1キャッシュのウェイ数 (1 = ダイレクトマップ)')
    ax2.set_ylabel('実行時間 (ミリ秒)')
    ax2.set_xscale('log', base=2) # x軸を2の対数スケールに
    ax2.set_xticks(data['L1_Way']) # x軸の目盛りをデータのウェイ数に合わせる
    ax2.get_xaxis().set_major_formatter(mticker.ScalarFormatter()) # 目盛りを通常の数値で表示
    ax2.grid(True, which="both", ls="--")
    # 各点に数値を表示
    for i, row in data.iterrows():
        ax2.text(row['L1_Way'], row['Execution_Time_ms'], f" {row['Execution_Time_ms']:.1f} ms", va='bottom', ha='center')

    # レイアウトを調整
    plt.tight_layout(rect=[0, 0, 1, 0.96])
    
    # グラフを画像ファイルとして保存
    output_filename = 'cache_performance_by_way.png'
    plt.savefig(output_filename)
    print(f"グラフを '{output_filename}' として保存しました。")
    
    # グラフを表示
    plt.show()


if __name__ == '__main__':
    # コマンドライン引数でファイル名が指定されていればそれを使う
    if len(sys.argv) > 1:
        plot_cache_performance(sys.argv[1])
    else:
        plot_cache_performance()
