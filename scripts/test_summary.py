import json
import os


def main():
    summary_file = os.environ.get("GITHUB_STEP_SUMMARY")
    if not summary_file:
        print("GITHUB_STEP_SUMMARY is not set.")
        return

    lines = [
        "### 🧪 PlatformIO Unit Test Results",
        "| Test Case | Status | Duration |",
        "| :--- | :---: | :---: |",
    ]

    if not os.path.exists("test_results.json"):
        lines.append(
            "| *No test results generated (Build or Setup Error)* | ⚠️ ERROR | - |"
        )
    else:
        with open("test_results.json", "r", encoding="utf-8") as f:
            data = json.load(f)

        for suite in data.get("suites", []):
            for case in suite.get("cases", []):
                name = case.get("name", "Unknown")
                status = case.get("status", "UNKNOWN")
                icon = "✅" if status == "PASSED" else "❌"
                duration = f"{case.get('duration', 0):.3f}s"
                lines.append(f"| `{name}` | {icon} {status} | {duration} |")

    with open(summary_file, "a", encoding="utf-8") as out:
        out.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()

