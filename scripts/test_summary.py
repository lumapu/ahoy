import json
import os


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

        for suite in suites:
            cases = suite.get("test_cases") or suite.get("cases") or []
            for case in cases:
                name = case.get("name", "Unknown")
                status = case.get("status", "UNKNOWN")
                if status == "PASSED":
                    passed_count += 1
                else:
                    failed_cases.append((name, status))

        failed_count = len(failed_cases)
        total_count = passed_count + failed_count

        if total_count == 0:
            lines.append("⚠️ **Warning:** No test cases parsed from JSON.")
        else:
            lines.append(
                f"**Summary:** ✅ {passed_count} passed | ❌ {failed_count} failed (Total: {total_count})\n"
            )

            if failed_count > 0:
                lines.append("#### Failed Tests")
                lines.append("| Test Case | Status |")
                lines.append("| :--- | :---: |")
                for name, status in failed_cases:
                    lines.append(f"| `{name}` | ❌ {status} |")
            else:
                lines.append("🎉 **All unit tests passed!**")

    output = "\n".join(lines) + "\n"
    print(output)

    if summary_file:
        with open(summary_file, "a", encoding="utf-8") as out:
            out.write(output)


if __name__ == "__main__":
    main()
