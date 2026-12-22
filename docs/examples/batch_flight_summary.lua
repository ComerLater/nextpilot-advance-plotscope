-- headless 脚本示例：用 app.call 命令通道编排数据集（无需 GUI）。
-- 跑法：plotscope-cli --script docs/examples/batch_flight_summary.lua
--
-- 能力边界（重要）：scripting 层只保留 commands.executeCommand 通道，不直连 Dataset，
-- 也不直连 toolbox 的加载/绘图（app.load / app.render 是明确的占位拒接）。
-- 因此 headless 脚本可用的 data.* 命令是 Starting 阶段注册的那批：
--   data.dataset.add / data.dataset.list / data.dataset.clear 等。
-- data.load / data.series / data.dataset.count 依赖更晚阶段或 GUI 服务，headless 下
-- 报 eunsupported；文件摄取与绘图请在 GUI 或带 toolbox 装配的环境里做。

-- 建若干数据集并汇总，全程走 app.call（与 GUI / CLI / MCP 同一条命令出口）。
local names = { "flight_01", "flight_02", "flight_03" }
local ids = {}
for _, name in ipairs(names) do
    local id = app.call("data.dataset.add", { name = name })
    assert(type(id) == "number", "data.dataset.add 应返回数值 id")
    ids[#ids + 1] = id
    print("created dataset: " .. name .. " -> id=" .. tostring(id))
end

local list = app.call("data.dataset.list")
assert(type(list) == "table", "data.dataset.list 应返回 table")
print("datasets now: " .. tostring(#list))

-- 清理：headless 进程退出即释放，这里显式 clear 演示写通道同样可用。
app.call("data.dataset.clear")
local after = app.call("data.dataset.list")
print("datasets after clear: " .. tostring(#after))
