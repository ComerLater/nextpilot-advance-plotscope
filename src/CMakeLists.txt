cmake_minimum_required(VERSION 3.22)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 依赖前缀：用 PS_DEPS_PREFIX（可持久化的独立 Qt/Lua 安装，不被系统镜像恢复）。
# 该前缀下是标准 usr/ 布局（include、lib、lib/cmake、lib/qt6/plugins），
# 一次性铺好后重装系统也不用重新 apt install。前缀由 python tools/setup/setup.py install qt 生成。
if(DEFINED ENV{PS_DEPS_PREFIX} AND EXISTS "$ENV{PS_DEPS_PREFIX}")
  set(PS_DEPS_PREFIX "$ENV{PS_DEPS_PREFIX}")
endif()
if(PS_DEPS_PREFIX)
  list(PREPEND CMAKE_PREFIX_PATH "${PS_DEPS_PREFIX}/usr/lib/x86_64-linux-gnu/cmake")
  link_directories("${PS_DEPS_PREFIX}/usr/lib/x86_64-linux-gnu")
  # 运行时（测试/程序）从同一个前缀加载 Qt，不依赖系统里有没有装。
  set(CMAKE_BUILD_RPATH "${PS_DEPS_PREFIX}/usr/lib/x86_64-linux-gnu")
endif()

# 复用仓库 deps/Qt：既有预设未设置 prefix 时自动指向 deps 下固定版本。
if(NOT DEFINED CMAKE_PREFIX_PATH OR CMAKE_PREFIX_PATH STREQUAL "")
  set(_ps_deps_qt "${CMAKE_SOURCE_DIR}/deps/Qt/6.2.4/gcc_64")
  if(EXISTS "${_ps_deps_qt}/lib/cmake/Qt6")
    set(CMAKE_PREFIX_PATH "${_ps_deps_qt}")
  endif()
endif()

# Core：所有层都要。Widgets/Svg：仅 GUI 层需要（CLI/headless 不链接）。
find_package(Qt6 REQUIRED COMPONENTS Core Widgets Svg Sql)

# 工作台模式（默认）：只有空工作台，业务地基与扩展一概不进构建。
option(PS_WORKBENCH_ONLY "只构建工作台（不含数据/绘图/协议/脚本等业务）" ON)

# 旧 product 装配层（App / assembly / 完整产品入口）已删除，业务模块尚未按
# VSCode 贡献模型重建。OFF 不再产出任何东西，显式拦截，避免 configure 在旧测试
# 目标上抛出难懂的 add_test 错误。
if(NOT PS_WORKBENCH_ONLY)
  message(FATAL_ERROR
    "PS_WORKBENCH_ONLY=OFF 暂不可用：完整产品入口已删除，等待按 VSCode 贡献模型重建。"
    " 当前只支持 PS_WORKBENCH_ONLY=ON（plotscope-minimal / plotscope-minimal-cli）。")
endif()

# === Rust kernel（数据地基）===
# Dataset 的数据本体、typed 表、ring、LOD、缓存、滤波全部由 Rust 实现；
# C++ 侧只 include ps_kernel.h 这一张 C ABI 门。ps-abi staticlib 路径相对 src/ 自身。
# 工作台模式下数据仍是中枢（plot 经 Dataset 门面读通道），故 kernel 随工作台一起编。
find_program(PS_CARGO NAMES cargo HINTS "$ENV{HOME}/.cargo/bin")
if(NOT PS_CARGO)
  message(FATAL_ERROR "找不到 cargo：Dataset 由 Rust kernel 管理，请先安装 rustup")
endif()
set(_ps_kernel_dir "${CMAKE_SOURCE_DIR}/src/contrib/common/dataset/kernel")

# --- Rust 工具链预检（纯本地判定，不联网）---
# `cargo` 是 rustup 的 shim：它在 WORKING_DIRECTORY（这里是 src/contrib/common/dataset/kernel/）读到 rust-toolchain.toml
# 的 channel，发现该工具链没装时会静默去 static.rust-lang.org 下载，国内网络下表现为
# "构建卡住十几分钟且没有任何输出"。这里在 configure 阶段就把这件事挑明，报错里直接给出
# 可执行的安装命令与镜像脚本，避免下一个人再靠猜。
# 设了 RUSTUP_TOOLCHAIN 时跳过：该环境变量的优先级高于 toolchain 文件，不会触发下载。
if(NOT DEFINED ENV{RUSTUP_TOOLCHAIN})
  file(STRINGS "${_ps_kernel_dir}/rust-toolchain.toml" _ps_tc_line REGEX "^channel[ \t]*=")
  if(_ps_tc_line)
    string(REGEX REPLACE "^channel[ \t]*=[ \t]*\"(.*)\".*" "\\1" _ps_tc_channel "${_ps_tc_line}")
    set(_ps_rustup_home "$ENV{RUSTUP_HOME}")
    if(NOT _ps_rustup_home)
      if(WIN32 AND DEFINED ENV{USERPROFILE})
        set(_ps_rustup_home "$ENV{USERPROFILE}/.rustup")
      else()
        set(_ps_rustup_home "$ENV{HOME}/.rustup")
      endif()
    endif()
    file(GLOB _ps_tc_installed "${_ps_rustup_home}/toolchains/${_ps_tc_channel}-*")
    if(NOT _ps_tc_installed)
      message(FATAL_ERROR
        "缺少 Rust 工具链 ${_ps_tc_channel}（由 src/contrib/common/dataset/kernel/rust-toolchain.toml 指定），"
        "构建时 rustup 会尝试联网下载 https://static.rust-lang.org，国内网络下常见长时间无响应。\n"
        "  先安装：rustup toolchain install ${_ps_tc_channel}\n"
        "  或用工程脚本（自动轮询代码里的国内镜像）：python tools/setup/setup.py install rust\n"
        "  若确定要用本机别的版本，显式设 RUSTUP_TOOLCHAIN 覆盖（本检查会跳过）。")
    endif()
    message(STATUS "[rust] 工具链 ${_ps_tc_channel} 已在 ${_ps_rustup_home} 安装，构建不会触发 rustup 联网")
  endif()
endif()

if(WIN32)
  set(_ps_kernel_lib "${_ps_kernel_dir}/target/release/ps_abi.lib")
else()
  set(_ps_kernel_lib "${_ps_kernel_dir}/target/release/libps_abi.a")
endif()
# 构建期必须用"门禁解析出来的那套 rustup/cargo"，不能靠调用者 shell 里恰好有多少级环境：
# cargo 是 rustup 的 shim，按 cwd 的 rust-toolchain.toml 解析 channel，而解析根是 RUSTUP_HOME。
# 门禁（setup.py prepare）已把受管 RUSTUP_HOME/CARGO_HOME 落进 configure 环境，
# 这里显式带进自定义命令——否则 generate 完的 VS/ninja 规则在别的进程里跑，
# 会回退到系统 ~/.rustup，出现"拒装/缺 manifest"这类只在构建期才炸的问题。
set(_ps_cargo_env "")
foreach(_ps_var RUSTUP_HOME CARGO_HOME)
  if(DEFINED ENV{${_ps_var}} AND NOT "$ENV{${_ps_var}}" STREQUAL "")
    list(APPEND _ps_cargo_env "${_ps_var}=$ENV{${_ps_var}}")
  endif()
endforeach()
add_custom_target(ps_kernel_cargo ALL
  COMMAND "${CMAKE_COMMAND}" -E env ${_ps_cargo_env}
          "${PS_CARGO}" build --manifest-path "${_ps_kernel_dir}/Cargo.toml" -p ps-abi --release
  WORKING_DIRECTORY "${_ps_kernel_dir}"
  BYPRODUCTS "${_ps_kernel_lib}")
add_library(ps_kernel INTERFACE)
add_dependencies(ps_kernel ps_kernel_cargo)
target_include_directories(ps_kernel INTERFACE "${_ps_kernel_dir}/include")
target_link_libraries(ps_kernel INTERFACE "${_ps_kernel_lib}")
find_package(Threads REQUIRED)
# Rust std 静态链进 C++ 可执行文件时需要的系统库。
# libm / libdl 是 POSIX 专有：Windows 上不存在 m.lib，CMAKE_DL_LIBS 也为空，
# 无条件链接会让 MSVC 报 LNK1181 无法打开 "m.lib"。
target_link_libraries(ps_kernel INTERFACE Threads::Threads)
if(UNIX)
  target_link_libraries(ps_kernel INTERFACE ${CMAKE_DL_LIBS} m)
endif()
if(WIN32)
  # Rust std 的 Windows 后端会引用 winsock、ntdll 与 futex 的原生符号，
  # 静态链进 C++ 可执行文件时必须显式补上这些系统库，否则 LNK2019。
  # synchronization 提供 WaitOnAddress / WakeByAddress*。
  target_link_libraries(ps_kernel INTERFACE
    ws2_32 ntdll userenv bcrypt advapi32 ole32 oleaut32 synchronization)
endif()

# === 公共基础头（header-only，最底层）===
# errors.h 归位到这里：dataset / registry / intent / uischema 等机制库共享，
# 又不让 core 与机制库形成循环依赖。必须先于 core 定义。
include("${CMAKE_SOURCE_DIR}/cmake/RuntimeDeploy.cmake")  # 提供 ps_deploy_windows_runtime_all，必须早于任何 add_subdirectory

# === 第三方源码统一根：仓库内 3rdparty ===
# 必须早于 libs：protocol 与 modules/script 都要链 lua::lua。
# 各子目录只引用 ${PS_THIRDPARTY_DIR}/<库>，不再各自拼 ../../../deps 之类的写死路径；
# 换落点、换目录布局只改这一处。
set(PS_THIRDPARTY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty"
    CACHE PATH "第三方锁版本库源码根目录")

# Lua 5.5.1（MIT）—— 脚本后端，源码编库（目标 lua::lua），Linux/Windows 吃同一份输入
add_subdirectory("${PS_THIRDPARTY_DIR}/lua" "${CMAKE_CURRENT_BINARY_DIR}/3rdparty/lua"
                 EXCLUDE_FROM_ALL)

# Scintilla 5.6.9 + Lexilla 5.6.0（HPND）—— 文本编辑器内核与 Lua/Python lexer。
# 只由产品侧编辑器 contribution 链接，不进 plotscope-minimal 闭包；见各自 VENDOR.md。
add_subdirectory("${PS_THIRDPARTY_DIR}/scintilla" "${CMAKE_CURRENT_BINARY_DIR}/3rdparty/scintilla"
                 EXCLUDE_FROM_ALL)
add_subdirectory("${PS_THIRDPARTY_DIR}/lexilla" "${CMAKE_CURRENT_BINARY_DIR}/3rdparty/lexilla"
                 EXCLUDE_FROM_ALL)

add_subdirectory(minimal/base/common)

# 实例化服务（VSCode platform/instantiation 对位）：按 id 注册/取用服务实例。
# 纯 Qt Core，headless 可用；不依赖任何机制库，故紧随 foundation 定义。
add_subdirectory(minimal/platform/instantiation)

# Arrow 导入导出通道（nanoarrow，纯转换库；不依赖 Qt/kernel/上层）。
if(NOT PS_WORKBENCH_ONLY)
  add_subdirectory(contrib/plotting/common/chart/arrow)
endif()

# === 注册表最小核（header-only，先于 core 定义）===

# === 数据地基（可独立链接，先于 core 定义）===
# 字节入口/出口契约（IInlet / IOutlet）：文件/流/串口共用，解析器是 inlet 的下游。
# 只给契约，不知道具体类型；具体类型由模块向期望注册表登记 opener。
add_subdirectory(contrib/common/inlet)
add_subdirectory(contrib/common/outlet)
# 业务对象树 registry（L1 机制库）：DatasetRegistry/InletRegistry/OutletRegistry 依赖它，工作台模式也要编。
add_subdirectory(contrib/common/registry)
# Dataset/DatasetRegistry 只依赖 Rust kernel + Qt Core + foundation。
# 数据中枢随工作台一起编：plot 经 Dataset 门面读通道，data contribution 管数据集生命周期。
add_subdirectory(contrib/common/dataset)

# 意图契约库：Intent/Job/执行器抽象，只依赖 foundation + Qt Core。

# 命令/键位/when 求值：纯数据契约库，headless 与 GUI 共用（契约 D7/D15）。
add_subdirectory(minimal/platform/contextkey)
add_subdirectory(minimal/platform/keybinding)
add_subdirectory(minimal/platform/commands)
# 菜单标识与注册（MenuId / MenuRegistry）：源与构建定义同处 platform/actions/common。
add_subdirectory(minimal/platform/actions)
add_subdirectory(minimal/workbench/contrib/debug/common)

# schema 契约与渲染：ParamSpec metadata -> FormSchema -> QWidget。
add_subdirectory(minimal/platform/theme)

# 通用 UI 控件库：跨模块复用的控件级底座（Transform/Filter/脚本配置弹窗）。
# 只依赖 libs + Qt，不含任何业务模块/dataset/toolbox 依赖。
add_subdirectory(minimal/base/browser)


# 格式解析器注册机制与契约（ParserService / SPI / Domain / ParserCatalog）：
# common 的 parse 半边——只认注册表，不认格式；实现在 toolbox 侧 PS_REGISTER_PARSER 注册。
add_subdirectory(contrib/common/parse)

# 协议包自用的消息解析门面（IMessageParser→uischema），工作台模式不编：
# 只有协议页贡献消费它；数据摄取走 ps_parser_core（无 uischema/L3 依赖）。
add_subdirectory(contrib/protocol/common/parser)
# 摄取逻辑库（IngestOrchestrator/Pipeline/ParserCatalog）：
# 只编不依赖已删 SettingsStore/Intent 的可编类；ScriptFacade 等死符号类物理删除。
add_subdirectory(contrib/common/persistentState)
add_subdirectory(contrib/dataset/ingest)

# 内置解析器实现（OBJECT 库，静态自注册进 ParserService）：
# 只编纯 SPI 实现（字节→批），不编依赖 Intent 的 CsvFormatParser/CustomProtocolFormatParser
# 声明层（那是 AppContext 工具箱的 IMessageParser 门面，data.load 不需要）。
add_library(ps_parsers_builtin OBJECT
    toolbox/common/CsvParser.cpp
    toolbox/common/CsvParser.h
    toolbox/common/CustomProtocolParser.cpp
    toolbox/common/CustomProtocolParser.h
    toolbox/common/PspxParser.cpp
    toolbox/common/PspxParser.h
)
target_include_directories(ps_parsers_builtin PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/toolbox/common)
# CustomProtocolParser 用 ps_protocol 的 SequentialCodec；PspxParser 同理。
target_link_libraries(ps_parsers_builtin PUBLIC ps_parser_core ps_protocol)
set_target_properties(ps_parsers_builtin PROPERTIES POSITION_INDEPENDENT_CODE ON)

# 运行态容器：AppContext + 设置 + 摄取 + 交互注册（唯一实例在 app）。
add_subdirectory(minimal/platform/configuration)
add_subdirectory(minimal/platform/log)
# MarkerSeverity 契约归位 platform/markers（对位 markers.ts:62）。
add_subdirectory(minimal/platform/markers)

# A0-M7h：VSCode platform 服务面补齐（workspace/environment/notification/dialogs/telemetry）。
# 均为纯 Qt Core 的 platform 服务，headless 与 GUI 共用；dialogs/telemetry 默认实现
# 不引入 QWidget（headless 安全），UI 呈现由上层注入。
add_subdirectory(minimal/platform/workspace)
add_subdirectory(minimal/platform/environment)
add_subdirectory(minimal/platform/storage)
add_subdirectory(minimal/platform/notification)
add_subdirectory(minimal/platform/dialogs)
add_subdirectory(minimal/platform/telemetry)
add_subdirectory(minimal/workbench/services/configuration)
add_subdirectory(minimal/workbench/services/notification)
add_subdirectory(minimal/workbench/services/dialogs)

# B7 core 已消亡：类型全部迁入 libs/*，消费者直接链对应库。
# recording 依赖已删的 AppContext 录制接缝，源码已物理删除（铁律不支持）。

# 工作台契约（VSCode 对位）：access 接口 + vscode.* 服务接口 + IWorkbenchContribution。
# 依赖 dataset/intent/recording/instantiation，故在这些地基库之后定义。
add_subdirectory(minimal/workbench/common)


# === 协议逻辑库（顺序段协议解码内核）===
# 纯逻辑（只 Qt Core），协议页与 SPI 解析器共用；工作台模式也编它，供协议页贡献使用。
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/contrib/protocol/common/protocol" "${CMAKE_CURRENT_BINARY_DIR}/contrib/protocol/common/protocol")
# 业务扩展整包不进构建——目录与代码原位保留，只是不编译、不测试。
# 接回一个扩展就把它从下面的跳过段里挪出来；一次只接一个，接一个绿一个。
if(PS_WORKBENCH_ONLY)
    message(STATUS "[装配] 工作台模式：跳过 contrib 子目录")
else()
add_subdirectory(contrib/common)
add_subdirectory(contrib/analysis)
add_subdirectory(contrib/workspace)
add_subdirectory(contrib/report)
# 工具箱按业务领域组织：common / autopilot / automotive / robotics / gnss。
# 每个领域一个包，静态自注册（PS_REGISTER_PACK）。
add_subdirectory(toolbox/common)
add_subdirectory(toolbox/autopilot)
add_subdirectory(toolbox/autopilot/apbin)
add_subdirectory(toolbox/automotive)
add_subdirectory(toolbox/automotive/mdf)
add_subdirectory(toolbox/automotive/blf)
add_subdirectory(toolbox/robotics)
add_subdirectory(toolbox/robotics/rosbag2)
add_subdirectory(toolbox/gnss)
endif()
# 工具箱装配层（Toolbox/PluginScanner）已并入 host：装配是组合根能力，
# 不属领域包。见 workbench/services/host/CMakeLists.txt。
# 注：code/（组合根 + 两个入口面）必须晚于 workbench/browser（ps_workbench_browser*）与
# workbench/services/assembly（ps_assembly、PS_PRODUCT_MODULES），入口才能链到它们。

# === GUI 第三方组件（复用仓库已 vendored 的源码，不联网、不引新依赖）===
# SARibbon（MIT）—— ribbon 结构层
# Qt-ADS（LGPL-2.1）—— 停靠系统，以共享库方式链接（老仓库同为 SHARED）
set(SARIBBON_BUILD_STATIC_LIBS ON CACHE BOOL "" FORCE)
set(SARIBBON_BUILD_EXAMPLES   OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS               OFF CACHE BOOL "" FORCE)
set(SARIBBON_USE_FRAMELESS_LIB OFF CACHE BOOL "" FORCE)
set(SARIBBON_INSTALL_IN_CURRENT_DIR OFF CACHE BOOL "" FORCE)
add_subdirectory("${PS_THIRDPARTY_DIR}/saribbon"
                 "${CMAKE_CURRENT_BINARY_DIR}/3rdparty/saribbon" EXCLUDE_FROM_ALL)
add_subdirectory("${PS_THIRDPARTY_DIR}/ads"
                 "${CMAKE_CURRENT_BINARY_DIR}/3rdparty/ads" EXCLUDE_FROM_ALL)

add_subdirectory(minimal/platform/product/common)
add_subdirectory(minimal/workbench/services/statusbar/browser)
add_subdirectory(minimal/workbench/browser/actions)
add_subdirectory(minimal/workbench/browser)

# ps_minimal：裸壳的唯一导出面。第三方/业务模块只链它，不逐个记 ps_workbench_browser/ps_workbench_common/...
# include 根导出到 src/，跨层 include 必须写 "minimal/platform/..."（见 ARCHITECTURE）。
add_library(ps_minimal INTERFACE)
target_include_directories(ps_minimal INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ps_minimal INTERFACE
    ps_workbench_browser ps_workbench_theme ps_base_browser ps_workbench_actions
    ps_configuration ps_log ps_statusbar ps_commands ps_contextkey ps_keybinding ps_product ps_actions ps_debug ps_contributions ps_views ps_workbench_common
    ps_instantiation ps_foundation ps_editor_group_model
    ps_workspace ps_environment ps_storage ps_notification ps_dialogs ps_telemetry
    ads::ads SARibbonBar::SARibbonBar
    Qt6::Widgets Qt6::Gui Qt6::Core)
target_compile_features(ps_minimal INTERFACE cxx_std_17)

# 扩展示例：只依赖 ps_minimal 的公开面，不链任何业务模块；不产出独立产品二进制。
add_subdirectory(contrib/examples/hello)

# scripting 是普通 Workbench Contribution：随产品目标链接，不进 minimal 闭包。
# 工作台模式也编它，便于单独验收 Lua 编辑器；不链接到 plotscope-minimal。
add_subdirectory(contrib/scripting)

# protocol 协议页同为普通 Workbench Contribution，工作台模式编它并链接到 plotscope。
add_subdirectory(contrib/protocol)

# plot 绘图页同为普通 Workbench Contribution，工作台模式编它并链接到 plotscope。
add_subdirectory(contrib/plotting)

# Scintilla 文本编辑器 Contribution：随产品目标链接，不进 minimal 闭包。
add_subdirectory(contrib/scintillaeditor)

# dataset 数据工作台 Contribution：进程级数据中枢 + 数据命令 + Ribbon + 状态栏。
# 地基库 ps_dataset / ps_context / ps_parser 已在上方（工作台模式）编入；数据贡献随产品目标链接。
# recording 依赖已删的 AppContext 录制接缝，属铁律不支持，源码已物理删除。
add_subdirectory(contrib/dataset)

# MCP stdio 桥 + AI 工具门面 Contribution：随产品目标链接，只在 plotscope 入口的 --mcp 路径启用。
add_subdirectory(contrib/mcp)


# 最小发行体入口只依赖 minimal 自身：产品入口在 minimal/code（GUI/CLI 两个 target），顶层 code/ 已删除。
add_subdirectory(minimal/code)

# 产品目标：复用 minimal 的唯一入口 workbench.cpp，只多链接 contribution。
# 不新增 main、不新增组合根；入口的产品身份仍是 minimal spec，产品差异只在链接面。
if(TARGET ps_contrib_scripting)
    add_executable(plotscope ${CMAKE_CURRENT_SOURCE_DIR}/minimal/code/electron-browser/workbench/workbench.cpp)
    # ps_parsers_builtin 是 OBJECT 库：内置解析器的 PS_REGISTER_PARSER 自注册 TU
    # 必须显式链进最终二进制（OBJECT 库经另一 OBJECT 库传递不会自动进 exe）。
    target_link_libraries(plotscope PRIVATE ps_contrib_scripting ps_contrib_protocol ps_contrib_plot ps_contrib_scintillaeditor ps_contrib_dataset ps_contrib_mcp ps_parsers_builtin ps_headless_services ps_minimal ps_workbench_browser ps_workbench_theme ps_base_browser ps_cli_core)
    set_target_properties(plotscope PROPERTIES AUTOMOC ON)
    # 与 plotscope-minimal 同一套 Windows 部署：产品目标也要把 Qt/runtime 放到 exe 旁，
    # 否则 ctest 起产品目标会 0xc0000135（DLL not found）。
    ps_deploy_windows_runtime(plotscope)
    ps_deploy_windows_qt(plotscope)
    add_test(NAME plotscope_contributions COMMAND plotscope --contributions)
    set_tests_properties(plotscope_contributions PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    add_test(NAME plotscope_smoke COMMAND plotscope --smoke)
    set_tests_properties(plotscope_smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    # plotscope-cli —— minimal+contrib 的 headless CLI（对位 VSCode cli.ts 的 CLI-only 分支）：
    # 复用同一份 cli.cpp 入口与 ps_cli_core 解析/诊断，只多链 contrib 让静态注册进进程级表。
    # 不建 QApplication、不起窗口，命令集与另外三个产物一致。
    ps_add_cli_target(plotscope-cli plotscope-cli)
    # contrib OBJECT 库的编辑器实现依赖 Widgets 符号，故补链 Qt6::Widgets/Gui；
    # 入口仍是 QCoreApplication，不建窗口——链接面带 Widgets ≠ 运行时起 GUI。
    target_link_libraries(plotscope-cli PRIVATE ps_contrib_scripting ps_contrib_protocol ps_contrib_plot ps_contrib_dataset ps_parsers_builtin ps_headless_services Qt6::Widgets Qt6::Gui)
    add_test(NAME plotscope-cli_contributions COMMAND plotscope-cli --contributions)
    add_test(NAME plotscope-cli_version COMMAND plotscope-cli --version)
    add_test(NAME plotscope-cli_help COMMAND plotscope-cli --help)
    add_test(NAME plotscope-cli_status COMMAND plotscope-cli --status)
    set_tests_properties(plotscope-cli_status PROPERTIES
        PASS_REGULAR_EXPRESSION "Version:.*\nOS Version:")
    # 贡献命令随链接面增长：--plot-types 只在链了 ps_contrib_plot 的 contrib 产物存在。
    add_test(NAME plotscope-cli_plot_types COMMAND plotscope-cli --plot-types)
    set_tests_properties(plotscope-cli_plot_types PROPERTIES
        PASS_REGULAR_EXPRESSION "timeseries")
    # --script：headless 装配壳服务 + Starting 贡献，脚本内 app.call 走 command 能力面。
    add_test(NAME plotscope-cli_script COMMAND plotscope-cli --script ${CMAKE_SOURCE_DIR}/tests/cli_script_demo.lua)
    set_tests_properties(plotscope-cli_script PROPERTIES
        PASS_REGULAR_EXPRESSION "cli script ok: dataset id")
endif()
# 空工作台独立产物：只链 ps_workbench_browser + libs + Qt，零模块（PS_BUILD_MINIMAL 默认 ON）。
# 装配层工具 / 基准产物（可链模块与工具箱）——工作台模式下业务模块不存在，bench 无从链接，
# 同样不进构建；接入扩展时随最后一个模块一起回来。
if(NOT PS_WORKBENCH_ONLY)
    add_subdirectory(contrib/tools)
endif()

# 最小工作台闭包守卫：递归检查 plotscope-minimal，业务 target 一个都不许进。
include(${CMAKE_SOURCE_DIR}/cmake/WorkbenchLinkGuard.cmake)
ps_guard_closure_has_no_business(plotscope-minimal)
