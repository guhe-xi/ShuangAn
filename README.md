# 双岸 · ShuangAn

[下载 Windows x64 程序（71.5 KiB）](https://github.com/guhe-xi/ShuangAn/releases/download/v1.1.2/ShuangAn-v1.1.2-x64.exe) · [版本说明和校验文件](https://github.com/guhe-xi/ShuangAn/releases/latest)

Windows 10 / 11 x64 局域网文件传输工具。桌面端和文件服务用 C 编写，手机端使用内嵌的 HTML、CSS 和 JavaScript。运行只需一个 EXE，无需 Python、.NET 或安装服务。

## 使用


1. 电脑连接手机热点或家用 Wi-Fi，运行 ShuangAn-v1.1.2-x64.exe。访客可扫描左侧联网码。已在同一网络的手机可跳过这一步。
2. 核对共享目录和本机 IPv4 地址。只需下载时请取消“允许上传”。按“开始共享”，手机扫码打开右侧文件页。
3. 手机左栏点“选择文件”，支持多选。点击列表中的文件可移除。右栏打开目标目录后点底部上传按钮。点击右栏文件可下载。同名文件不会覆盖，单文件上传上限 2 GiB。完成后按“停止共享”。
4. 切换网络后先停止共享，再点击“重新读取 Wi-Fi”。重新开始时会生成新访问码。

## 隐私与限制

- 仅在可信网络使用。网页采用 HTTP 明文传输，持码者可访问所选目录及子目录。Windows 防火墙、访客网络或热点隔离可能阻止连接，程序不会修改这些设置。
- 仅查询当前连接的 Wi-Fi 配置。若 Windows 不提供密码，可手动输入。联网码含密码，避免对外发布截图。退出时只将上次有效目录写入 %LOCALAPPDATA%\双岸\settings.json，启动时不会自动开启文件共享。
- 通过 Windows 枚举普通本机 SMB 目录。网页访问由本程序按当前 Windows 用户权限提供，不会创建或更改 SMB 共享。没有枚举权限时可手选目录。
- 使用传统 Windows 路径长度限制。隐藏、系统文件及链接目录不显示。初次运行默认使用可用的普通共享目录，或程序旁的“交换文件”目录。
- 本地构建未做代码签名。已在 Windows 11 家庭中文版 x64 测试，未在 Windows 10 或手机上实测。

## 构建与测试

将 TinyCC 0.9.27 win64 的 tcc.exe 放入 PATH，或将工具链解压到上级目录的 build\tcc。使用 PowerShell 在本目录执行 .\build.ps1，生成 out\ShuangAn-v1.1.2-x64.exe。运行无需编译器。

测试使用 Python 3。先执行 .\build.ps1 -QA，再执行 python verify.py 和 python test_desktop.py。前者测试本机回环服务，后者启动隐藏的正式 EXE 并隔离配置目录。测试仅输出 Wi-Fi 读取是否成功。preview.ps1 用模拟数据渲染界面。

## 第三方组件

- [Nayuki QR Code generator v1.8.0](https://github.com/nayuki/QR-Code-generator/tree/v1.8.0/c)，MIT。
- [picohttpparser](https://github.com/h2o/picohttpparser)，使用 MIT 许可。

许可说明见 vendor 中的源文件，也嵌入 EXE，可在共享服务的 /licenses 路径查看。
