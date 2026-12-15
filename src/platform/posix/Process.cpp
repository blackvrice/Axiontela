// posix 구현 — CMake 가 posix 대상에서만 컴파일한다 (src/platform/posix/).
#include <axiontela/platform/Process.hpp>

#include <algorithm>
#include <chrono>
#include <format>
#include <limits>
#include <thread>
#include <vector>

#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;

namespace axiontela::inline AXIONTELA_ABI_NAMESPACE::process {
namespace {


} // namespace

Expected<ProcessResult> runProcess(std::span<const std::string> argv, const std::filesystem::path& cwd,
                                   usize maxOutputBytes) {
    if (argv.empty()) {
        return makeError(ErrorCode::InvalidArgument, "실행할 프로그램이 없다");
    }
    ProcessResult result;
    int fds[2];
    if (pipe(fds) != 0) {
        return makeError(ErrorCode::IoError, "파이프를 만들 수 없다");
    }
    (void)fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    (void)fcntl(fds[1], F_SETFD, FD_CLOEXEC);
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDERR_FILENO);
    posix_spawn_file_actions_addclose(&actions, fds[0]);
    posix_spawn_file_actions_addclose(&actions, fds[1]);
    if (!cwd.empty()) {
        posix_spawn_file_actions_addchdir_np(&actions, cwd.c_str()); // glibc 2.29+ · macOS 10.15+
    }
    std::vector<std::string> args(argv.begin(), argv.end());
    std::vector<char*> cargs;
    for (std::string& a : args) {
        cargs.push_back(a.data());
    }
    cargs.push_back(nullptr);
    pid_t pid = 0;
    const int rc = posix_spawnp(&pid, cargs[0], &actions, nullptr, cargs.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(fds[1]);
    if (rc != 0) {
        close(fds[0]);
        if (rc == ENOENT) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 를 찾을 수 없다", argv[0]));
        }
        return makeError(ErrorCode::IoError, std::format("'{}' 를 띄울 수 없다: {}", argv[0], std::strerror(rc)));
    }
    char buf[4096];
    for (;;) {
        const ssize_t got = read(fds[0], buf, sizeof(buf));
        if (got > 0) {
            if (result.output.size() < maxOutputBytes) {
                const usize remaining = maxOutputBytes - result.output.size();
                result.output.append(buf, std::min(static_cast<usize>(got), remaining));
            }
            continue;
        }
        if (got < 0 && errno == EINTR) {
            continue;
        }
        break;
    }
    close(fds[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    result.exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
    return result;
}

// ---- spawnProcess (v0.8 ST-06-9) ----

struct ChildProcess::Impl {
    pid_t pid = 0;
    std::optional<int> exit;
    ~Impl() {
        if (pid > 0 && !exit) {
            // 프로세스 그룹 전체 (spawnProcess 가 자식을 자기 그룹의 우두머리로 띄운다 — 셸의 자손까지)
            if (kill(-pid, SIGKILL) != 0) {
                kill(pid, SIGKILL);
            }
            int status = 0;
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
            }
        }
    }
};

ChildProcess::ChildProcess(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}
ChildProcess::~ChildProcess() = default;

std::optional<int> ChildProcess::poll() {
    if (!m_impl) {
        return std::nullopt;
    }
    if (!m_impl->exit) {
        int status = 0;
        if (waitpid(m_impl->pid, &status, WNOHANG) == m_impl->pid) {
            m_impl->exit = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
        }
    }
    return m_impl->exit;
}

void ChildProcess::terminate() {
    if (!m_impl) {
        return;
    }
    if (!poll()) {
        // 그룹 전체 — IDE 터미널의 sh -c … 가 띄운 자손까지 (PR #1 리뷰). 그룹을 만들지 못했으면 그 프로세스만
        if (kill(-m_impl->pid, SIGTERM) != 0) {
            kill(m_impl->pid, SIGTERM);
        }
    }
}

bool ChildProcess::waitFor(u32 ms) {
    if (!m_impl) {
        return false;
    }
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (!poll() && std::chrono::steady_clock::now() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return poll().has_value();
}

u64 ChildProcess::pid() const noexcept {
    return m_impl ? static_cast<u64>(m_impl->pid) : 0;
}

Expected<std::unique_ptr<ChildProcess>> spawnProcess(std::span<const std::string> argv, const SpawnOptions& options) {
    if (argv.empty()) {
        return makeError(ErrorCode::InvalidArgument, "실행할 프로그램이 없다");
    }
    const std::string logPath = options.logFile.empty() ? std::string("/dev/null") : options.logFile.string();
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, logPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO);
    const std::string dir = options.cwd.string();
    if (!dir.empty()) {
        posix_spawn_file_actions_addchdir_np(&actions, dir.c_str());
    }
    std::vector<std::string> args(argv.begin(), argv.end());
    std::vector<char*> cargs;
    for (std::string& a : args) {
        cargs.push_back(a.data());
    }
    cargs.push_back(nullptr);
    // 자식을 새 프로세스 그룹의 우두머리로 (pgid = 자식 pid) — terminate · 소멸이 kill(-pid) 로 자손까지 끝낸다
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attr, 0);
    pid_t pid = 0;
    const int rc = posix_spawnp(&pid, cargs[0], &actions, &attr, cargs.data(), environ);
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&actions);
    if (rc != 0) {
        if (rc == ENOENT) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 를 찾을 수 없다", argv[0]));
        }
        return makeError(ErrorCode::IoError, std::format("'{}' 를 띄울 수 없다: {}", argv[0], std::strerror(rc)));
    }
    auto impl = std::make_unique<ChildProcess::Impl>();
    impl->pid = pid;
    return std::make_unique<ChildProcess>(std::move(impl));
}

Expected<u64> spawnDetached(std::span<const std::string> argv, const std::filesystem::path& cwd) {
    if (argv.empty()) {
        return makeError(ErrorCode::InvalidArgument, "실행할 프로그램이 없다");
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO);
    const std::string dir = cwd.string();
    if (!dir.empty()) {
        posix_spawn_file_actions_addchdir_np(&actions, dir.c_str());
    }
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
#if defined(POSIX_SPAWN_SETSID)
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSID); // 새 세션 — 부모의 터미널 · 신호 묶음 밖
#endif
    std::vector<std::string> args(argv.begin(), argv.end());
    std::vector<char*> cargs;
    for (std::string& a : args) {
        cargs.push_back(a.data());
    }
    cargs.push_back(nullptr);
    pid_t pid = 0;
    const int rc = posix_spawnp(&pid, cargs[0], &actions, &attr, cargs.data(), environ);
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&actions);
    if (rc != 0) {
        if (rc == ENOENT) {
            return makeError(ErrorCode::NotFound, std::format("'{}' 를 찾을 수 없다", argv[0]));
        }
        return makeError(ErrorCode::IoError, std::format("'{}' 를 띄울 수 없다: {}", argv[0], std::strerror(rc)));
    }
    return static_cast<u64>(pid);
}

bool processAlive(u64 pid) {
    if (pid == 0 || pid > static_cast<u64>(std::numeric_limits<pid_t>::max())) {
        return false;
    }
    const auto p = static_cast<pid_t>(pid);
    int status = 0;
    const pid_t reaped = waitpid(p, &status, WNOHANG); // 이 프로세스의 자식이면 거둔다 — 좀비는 kill(0) 에 산 것으로 보인다
    if (reaped == p) {
        return false;
    }
    if (reaped == 0) {
        return true; // 자식이고 아직 돈다
    }
    return kill(p, 0) == 0 || errno == EPERM; // 자식이 아니다 (ECHILD) — 있는지만
}

u64 currentProcessId() {
    return static_cast<u64>(getpid());
}

} // namespace axiontela::process
