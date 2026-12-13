from collections import Counter
import json
import os


def test_module(name):
    if name.startswith(("SchedulerTest.")):
        return "Core"
    if name.startswith(("SunEventsTest.", "HelperTest.", "MutexLockTest.", "SampleWindowTest.", "JsonHelperTest.", "MaxPowerTest.", "FreeRtosMutexTest.")):
        return "Utils"
    if name.startswith(("WiFiDnsResolverTest.", "EspOtaFlasherTest.")):
        return "Network"
    if name.startswith(("HmPacketTest.", "Cmt2300aTest.", "HmEncryptionTest.", "Nrf24Test.", "RadioTest.", "NrfRadioTest.", "AhoyInverterInfoTest.", "CommQueueTest.", "AhoyAlarmParserTest.", "HmInverterTest.", "InverterProcessorTest.")):
        return "Inverter"
    if name.startswith(("ComponentControlTest.", "ComponentTest.")):
        return "Component"
    if name.startswith(("FlatMapTest.", "SubscriptionTopicTest.", "DataRegistryTest.", "DataPointTest.", "DataStoreTest.")):
        return "Data Manager"
    if name.startswith(("MqttTopicTest.", "MqttPayloadTest.", "MqttSubscriberTest.")):
        return "MQTT"
    if name.startswith(("HttpUrlParserTest.", "HttpHeaderParserTest.", "HttpHeaderParserDetailTest.", "HttpChunkedDecoderTest.", "HttpRequestBuilderTest.", "HttpTypesTest.", "BufferStreamTest.", "HttpClientQueueTest.", "HttpRequestContextTest.", "AsyncTcpConnectionTest.", "TcpConnectionInterfaceTest.")):
        return "Http"
    if name.startswith(("Powermeter", "Shelly3EmHttpTest.", "ShellyPro3EmHttpTest.", "EcotrackerHttpTest.", "TasmotaHttpTest.", "ShrdzmHttpTest.", "TasmotaOtteloTcHttpTest.", "ShellyPro3EmAhoyScriptHttpTest.", "TasmotaOtteloTasHttpTest.")):
        return "Power Meter"
    if name.startswith(("PidTest.", "ZeroExport", "AcReduction/AcFallschirmTest.")):
        return "Zero Export"
    print(f"Group Other: {name}")
    return "Other"


def main():
    summary_file = os.environ.get("GITHUB_STEP_SUMMARY")
    json_path = "test_results.json"

    lines = ["### 🧪 PlatformIO Unit Test Results"]

    if not os.path.exists(json_path):
        lines.append(f"⚠️ **Error:** File `{json_path}` not found (Build or Setup Error).")
    else:
        with open(json_path, "r", encoding="utf-8") as f:
            data = json.load(f)

        suites = data.get("test_suites") or data.get("suites") or []
        passed_count = 0
        failed_cases = []
        runner_error_count = 0
        module_counts = {module: Counter() for module in ("Core", "Utils", "Network", "Inverter", "Component", "Data Manager", "MQTT", "Http", "Power Meter", "Zero Export", "Other")}

        for suite in suites:
            cases = suite.get("test_cases") or suite.get("cases") or []
            for case in cases:
                status = case.get("status", "UNKNOWN")
                if status not in ("SKIPPED", "ERRORED"):
                    counts = module_counts[test_module(case.get("name", ""))]
                    counts["passed" if status == "PASSED" else "failed"] += 1
                if status == "PASSED":
                    passed_count += 1
                elif status != "SKIPPED":
                    runner_error_count += status == "ERRORED"
                    failed_cases.append(case)

        failed_count = len(failed_cases) - runner_error_count
        total_count = passed_count + failed_count

        if not total_count and not runner_error_count:
            lines.append(f"No test cases found in `{json_path}`.")
        else:
            lines.append(
                f"**Summary** | {passed_count} passed | {failed_count} failed | "
                f"{runner_error_count} runner errors | {total_count} tests"
            )

        if total_count:
            lines.extend(["", "| Module | Passed | Failed |", "| :--- | ---: | ---: |"])
            for module, counts in module_counts.items():
                if counts:
                    lines.append(f"| {module} | {counts['passed']} | {counts['failed']} |")

        if failed_cases:
            lines.extend(["", "#### Failures and Runner Errors"])
            for case in failed_cases:
                name = case.get("name", "Unknown")
                status = case.get("status", "UNKNOWN")
                lines.extend(["", f"**{status}** `{name}`"])
                diagnostics = [
                    line for line in (case.get("stdout") or "").splitlines()
                    if not line.startswith(("[ RUN ", "[  FAILED"))
                ]
                if case.get("exception"):
                    diagnostics.append(case["exception"])
                if any(diagnostics):
                    lines.extend(["", "````text", *diagnostics, "````"])
                elif case.get("message"):
                    lines.append(case["message"])

    output = "\n".join(lines) + "\n"
    print(output)

    if summary_file:
        with open(summary_file, "a", encoding="utf-8") as out:
            out.write(output)


if __name__ == "__main__":
    main()
