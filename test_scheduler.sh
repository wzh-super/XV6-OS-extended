#!/bin/bash

# 调度器测试脚本
# 用法: ./test_scheduler.sh [SCHEDULER_TYPE]
# SCHEDULER_TYPE 可以是: RR, PRIORITY, MLFQ, 或 all

set -e  # 遇到错误立即退出

# 显示使用说明
show_usage() {
    echo "用法: $0 [SCHEDULER_TYPE]"
    echo ""
    echo "SCHEDULER_TYPE 选项:"
    echo "  RR         - 测试 Round-Robin 调度器"
    echo "  PRIORITY   - 测试优先级调度器"
    echo "  MLFQ       - 测试多级反馈队列调度器"
    echo "  all        - 依次测试所有调度器"
    echo ""
    echo "示例:"
    echo "  $0 RR"
    echo "  $0 PRIORITY"
    echo "  $0 all"
    echo ""
}

# 运行单个调度器测试
run_test() {
    local scheduler=$1

    make clean > /dev/null 2>&1
    make build > /dev/null 2>&1
    make run_test SCHEDULER_TYPE=${scheduler}
}

# 运行所有调度器测试
run_all_tests() {
    local schedulers=("RR" "PRIORITY" "MLFQ")

    for scheduler in "${schedulers[@]}"; do
        run_test "$scheduler"
        echo ""
    done
}

# 主程序
main() {
    # 检查是否在正确的目录
    if [ ! -f "Makefile" ]; then
        echo "错误: 未找到 Makefile"
        exit 1
    fi

    # 解析参数
    if [ $# -eq 0 ]; then
        show_usage
        exit 1
    fi

    local scheduler_type="$1"

    case "$scheduler_type" in
        RR|PRIORITY|MLFQ)
            run_test "$scheduler_type"
            ;;
        all)
            run_all_tests
            ;;
        -h|--help|help)
            show_usage
            exit 0
            ;;
        *)
            echo "错误: 未知的调度器类型: $scheduler_type"
            show_usage
            exit 1
            ;;
    esac
}

# 执行主程序
main "$@"
