# Saleae Logic 2 单总线协议分析插件 (`SingleWireAnalyzer`)

这是一个基于官方 **Saleae Analyzer SDK (C++)** 开发的 **Logic 2 原生底层协议分析器（Custom Low-Level Analyzer）**，编译为 Windows 64 位 `.dll` 插件后可直接安装到 Saleae Logic 2，实现自动读取、分析并在波形时间轴与数据表中显示 **DHT11 / DHT22 (AM2302)** 以及**自定义单总线脉宽编码信号**。

---

## 核心功能

* **DHT11 原生解析**
  * 自动识别主机启动信号（≥ 10 ms 低电平，兼容常见 18~25 ms 驱动）、80 µs/80 µs 从机应答（ACK）与 40 bit 脉宽数据。
  * 完整支持奥松 V1.3+ 新版小数位及 Byte3 Bit7 负温度标志，自动计算 8 bit 累加校验和。
* **DHT22 / AM2302 原生解析**
  * 自动识别 ≥ 0.5 ms 启动低电平、ACK 握手与 16 bit 符号-幅值格式温湿度及校验和。
* **通用自定义单总线模式（Custom Single-Wire）**
  * 支持自定义：**起始脉冲最小宽度**、**起始极性（低有效/高有效）**、**是否包含 ACK 握手**、**脉宽编码方式（高/低电平脉宽、长=1 或短=1）**、**位宽（1~64 bit）**、**MSB/LSB 位序**、**末字节 8-bit 校验和**。
  * 除 DHT 系列外，也可解析 NEC 红外等类似脉宽单总线协议。
* **原生 Logic 2 可视化与数据表**
  * **时间轴彩色气泡**：分段展示 `Start`、`ACK`、`Humidity`、`Temp`、`Checksum (OK/ERR)` 或自定义 `Byte 0..N`，错误自动标红。
  * **逐 Bit 标记**：在每个 bit 的数据脉冲中心自动标注 `0` / `1` Marker，放大即可核对每一位的精确脉宽。
  * **Data Table (`FrameV2`)**：右侧数据表自动汇总每一帧的 `humidity`、`temperature`、`checksum_ok`、`raw_hex`、`raw_bytes`、`status`，并支持串联自定义 Python HLA。
  * **CSV 导出**：支持将分析结果直接导出为 `.csv` / `.txt`。
  * **内置模拟波形生成器**：无硬件时也可在 Logic 2 Demo/Simulation 模式下直接跑出 DHT11 / DHT22 / 自定义模拟波形验证效果。

---

## 一、通过 GitHub Actions 自动编译 `.dll`（无需本机安装 Visual Studio）

本项目已配置好 `.github/workflows/build.yml`，推送到 GitHub 后会自动使用官方 MSVC x64 环境运行单元测试并编译出 `SingleWireAnalyzer.dll`。

1. 在 GitHub 上新建一个空仓库（公开或私有均可），例如 `Logic2-SingleWire-Analyzer`。
2. 在本目录打开终端，执行以下命令推送代码：

```powershell
git init
git add .
git commit -m "Initial Logic 2 Single-Wire Analyzer plugin"
git branch -M main
git remote add origin https://github.com/<你的用户名>/Logic2-SingleWire-Analyzer.git
git push -u origin main
```

3. 打开 GitHub 仓库页面的 **Actions** 标签页，等待 `Build Logic 2 Single-Wire Analyzer (.dll)` 运行完成（约 1~2 分钟）。
4. 点击该次运行记录，在页面底部的 **Artifacts** 区域下载 **`SingleWireAnalyzer-windows-x64`** 压缩包，解压即可得到 **`SingleWireAnalyzer.dll`**。

> **提示**：如果你推送一个版本标签（如 `git tag v1.0.0; git push origin v1.0.0`），GitHub Actions 还会自动在仓库的 **Releases** 页面发布可直接下载的 `.dll` 和 `.zip`。

---

## 二、安装到 Saleae Logic 2

1. 在本机创建一个专门存放插件的目录（**建议纯英文路径**），例如：
   `C:\SaleaePlugins\`
2. 将解压得到的 **`SingleWireAnalyzer.dll`** 复制到该目录中。
3. 打开 **Saleae Logic 2**：
   * 点击右上角齿轮 / 菜单 **Settings（设置）**（或 `Edit -> Preferences`）。
   * 找到 **Custom Low Level Analyzers**，点击浏览并选择 `C:\SaleaePlugins\` 目录。
   * **完全关闭并重启 Logic 2**。
4. 在右侧 **Analyzers（分析器）** 面板点击 `+`，即可看到 **`Single-Wire (DHT11/DHT22)`**！

---

## 三、参数配置说明

| 参数项 | 说明 | 默认值 |
| :--- | :--- | :--- |
| **Data** | 连接单总线信号的数字通道 | 必选 |
| **Protocol** | 协议模式：`DHT11` / `DHT22 / AM2302` / `Custom Single-Wire` | `DHT11` |
| **Bit 0/1 Threshold (us)** | 判定长/短脉宽的微秒阈值（所有模式均生效，DHT11/22 标准 0 为 ~27 µs、1 为 ~70 µs） | `48` |
| **Custom: Start Pulse Min (us)** | 自定义模式下的起始脉冲最小宽度（µs） | `500` |
| **Custom: Start Polarity** | 起始脉冲极性（低有效空闲高 / 高有效空闲低） | `Active LOW` |
| **Custom: Expect ACK Pulse** | 起始信号后是否存在两段式应答握手 | `开启` |
| **Custom: Bit Encoding** | 测量高电平或低电平脉宽，以及长脉冲代表 `1` 还是 `0` | `HIGH Long = 1` |
| **Custom: Data Bits** | 每帧数据总位数（1~64 bit） | `40` |
| **Custom: Bit Order** | 组字节位序（`MSB First` / `LSB First`） | `MSB First` |
| **Custom: 8-bit Sum Checksum** | 是否将末字节作为前序字节累加低 8 位校验 | `开启` |

### 推荐采样率
* **DHT11 / DHT22**：建议 Logic 2 采样率设为 **≥ 1 MS/s（推荐 4 MS/s 或更高）**，保证微秒级脉宽测量精确。

---

## 四、无硬件快速验证（Logic 2 模拟模式）

1. 未插逻辑分析仪时启动 Logic 2（进入 Simulation / Demo 模式）。
2. 添加 **`Single-Wire (DHT11/DHT22)`** 分析器，通道选 `D0`，模式选 `DHT11` 或 `DHT22 / AM2302`。
3. 点击 **Start** 采集约 100 ms，即可看到插件自动生成并解析出正常温湿度、负温度以及刻意构造的校验错误演示波形。
