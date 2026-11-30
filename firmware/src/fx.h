// 汇率：美元 / 人民币，带走势。
//
// 数据源：Frankfurter 免费参考汇率 API，无需 key。
// 固件请求 v2 /rates 时间序列：一个请求拿到整个区间，响应为
// [{date, base, quote, rate}, ...]，避免在无 PSRAM 的设备上重复握手。
//
// 解析器同时兼容旧 v1 的两种 rates 对象：
//   - date -> {CNY: rate}
//   - date -> rate
// 这样旧缓存/部署数据不会因为 API 主版本迁移而全部失效。
//
// ⚠️ 这是参考汇率，不是银行结售汇价；不同来源/时段的报价可能有差异。
#pragma once
#include "globals.h"

void fxEnter();
void fxExit();
void fxUpdate();
void fxKey(char k);
void drawFx();        // 第1页：现价 + 日变化 + 走势图
void drawFxDays();    // 第2页：最近若干个交易日的收盘列表

// 拼出当前窗口对应的请求 URL。给串口的 FXDUMP 用——它必须打**同一条** URL，
// 否则"照着 dump 的形状写了解析器却还是不工作"就成了新的谜题。
void fxBuildUrl(char* out, size_t n);

// Current number of decoded points; used by the desktop UI simulator.
int fxPointCount();

#if defined(ROZA_UI_SIMULATOR)
// Parse a raw JSON fixture without the production v2 transport filter.
int fxParsePayloadForTest(const String& payload);
#endif
