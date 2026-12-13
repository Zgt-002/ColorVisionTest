# 色觉识别测试

基于 Qt Widgets 和 C++ 的中文桌面程序，用于练习识别色觉题图中的数字和图形。

## 功能

- 内置《色盲检查图》第 5 版（65 题）和第 6 版（48 题）题库，可单独练习，也可混合练习全部 113 题。
- 每题从六个选项中作答。题目和选项顺序随机，题图可保持正常、旋转 180° 或随机选择方向。
- 每题默认限时 10 秒，可在开始前调整。超时记为未作答，也可以随时结束测试并查看结果。
- 结果页汇总答对、答错、未作答的题数及平均用时。点击用时表头可排序，双击题目可回看题图和答案。

## 构建与运行

需要 Qt Widgets、`qmake` 和支持 C++17 的编译器。在 Qt Creator 中打开 `ColorVisionTest/ColorVisionTest.pro`，选择已配置的 Qt 构建套件后运行。

在 macOS 或 Linux 上也可以从仓库根目录执行以下命令。

```sh
mkdir -p ColorVisionTest/build/local
cd ColorVisionTest/build/local
qmake ../../ColorVisionTest.pro
make
```

构建后，在 macOS 打开 `ColorVisionTest.app`，在 Linux 运行 `./ColorVisionTest`。题库随程序一起构建，启动后选择图册、每题限时和题图方向即可开始。
