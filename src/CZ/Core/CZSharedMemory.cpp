#include <CZ/Core/CZSharedMemory.h>
#include <CZ/Core/CZLog.h>
#include <cerrno>
#include <cstring>
#include <random>
#include <unistd.h>

using namespace CZ;

static std::string GenerateUniqueName() noexcept
{
    static std::mt19937 rng(std::random_device{}());
    static std::uniform_int_distribution<int> dist(0, 999999);
    return "/cz_shm_" + std::to_string(dist(rng));
}

std::shared_ptr<CZSharedMemory> CZSharedMemory::Make(size_t size, int oflag, mode_t mode) noexcept
{
    if (size == 0)
        return {};

    for (int attempts = 0; attempts < 999999; attempts++)
    {
        const std::string name { GenerateUniqueName() };

        const int fd { shm_open(name.c_str(), oflag, mode) };

        if (fd < 0)
        {
            // Only another name may help if it's taken
            if (errno == EEXIST || errno == EINTR)
                continue;

            CZLog(CZError, CZLN, "shm_open failed: {}", strerror(errno));
            return {};
        }

        if (ftruncate(fd, size) < 0)
        {
            CZLog(CZError, CZLN, "ftruncate failed: {}", strerror(errno));
            ::close(fd);
            shm_unlink(name.c_str());
            return {};
        }

        void *addr { mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0) };

        if (addr == MAP_FAILED)
        {
            CZLog(CZError, CZLN, "mmap failed: {}", strerror(errno));
            ::close(fd);
            shm_unlink(name.c_str());
            return {};
        }

        return std::shared_ptr<CZSharedMemory>(new CZSharedMemory(size, fd, addr, name));
    }

    return {};
}

bool CZSharedMemory::resize(size_t newSize) noexcept
{
    if (newSize == m_size)
        return true;

    if (newSize == 0 || ftruncate(m_fd, newSize) < 0)
        return false;

    void *newMap { mmap(nullptr, newSize, PROT_READ | PROT_WRITE, MAP_SHARED, m_fd, 0) };

    if (newMap == MAP_FAILED)
    {
        // The current map stays, so must what it shows
        if (ftruncate(m_fd, m_size) < 0)
            CZLog(CZError, CZLN, "ftruncate failed: {}", strerror(errno));

        return false;
    }

    munmap(m_map, m_size);
    m_map = newMap;
    m_size = newSize;
    return true;
}

CZSharedMemory::~CZSharedMemory() noexcept
{
    if (m_map)
        munmap(m_map, m_size);

    if (m_fd >= 0)
        ::close(m_fd);

    if (!m_name.empty())
        shm_unlink(m_name.c_str());
}

int CZSharedMemory::fd() const noexcept
{
    return m_fd;
}

const std::string &CZSharedMemory::name() const noexcept
{
    return m_name;
}

void *CZSharedMemory::map() const noexcept
{
    return m_map;
}

size_t CZSharedMemory::size() const noexcept
{
    return m_size;
}

CZSharedMemory::CZSharedMemory(size_t size, int fd, void *map, const std::string &name) noexcept :
    m_size(size), m_fd(fd), m_map(map), m_name(name) {}
