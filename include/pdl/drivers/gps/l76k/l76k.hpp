#pragma once

#include <array>
#include <limits>
#include <pdl/interfaces/uart_device.hpp>

namespace pdl::gps
{
inline constexpr double unavailable = std::numeric_limits<double>::quiet_NaN();

struct UtcTime
{
    bool valid{};
    std::uint8_t hour{}, minute{}, second{};
    std::uint16_t millisecond{};
};
struct UtcDate
{
    bool valid{};
    std::uint16_t year{};
    std::uint8_t month{}, day{};
};
struct Position
{
    // Signed decimal degrees; NaN when absent. South and west are negative.
    double latitude_deg{unavailable}, longitude_deg{unavailable};
};
struct RmcData
{
    bool received{}, valid{};
    UtcTime utc;
    UtcDate date;
    Position position;
    double speed_knots{unavailable}, speed_kmh{unavailable}, course_deg{unavailable};
    char status{'V'}, mode{'N'};
};
struct GgaData
{
    bool received{}, valid{};
    UtcTime utc;
    Position position;
    std::uint8_t quality{}, satellites_used{};
    double hdop{unavailable}, altitude_m{unavailable}, geoid_separation_m{unavailable};
};
struct GsaData
{
    bool received{};
    char mode{};
    std::uint8_t fix_type{}, system_id{}; // 1=no fix, 2=2D, 3=3D; system 1=GPS,2=GL,4=BD
    std::array<std::uint16_t, 12> satellite_ids{};
    double pdop{unavailable}, hdop{unavailable}, vdop{unavailable};
};
struct Satellite
{
    std::uint16_t id{};
    double elevation_deg{unavailable}, azimuth_deg{unavailable}, cn0_db_hz{unavailable};
};
struct GsvData
{
    bool received{}; // Only complete, sequential multipart groups are published.
    std::uint8_t satellites_visible{}, satellite_count{};
    std::array<Satellite, 32> satellites{};
};
struct VtgData
{
    bool received{}, valid{};
    char mode{'N'};
    double course_deg{unavailable}, speed_knots{unavailable}, speed_kmh{unavailable};
};
struct GllData
{
    bool received{}, valid{};
    UtcTime utc;
    Position position;
};
struct ZdaData
{
    bool received{};
    UtcTime utc;
    UtcDate date;
};
enum class Sentence : std::uint8_t { none, rmc, gga, gsa, gsv, vtg, gll, zda };
struct L76kData
{
    // Latest record of each sentence, not an atomic navigation epoch.
    RmcData rmc;
    GgaData gga;
    std::array<GsaData, 3> gsa{}; // GPS, GLONASS, BeiDou
    std::array<GsvData, 3> gsv{}; // GPS (including QZSS), GLONASS, BeiDou
    VtgData vtg;
    GllData gll;
    ZdaData zda;
    Sentence last_sentence{Sentence::none};
    std::uint32_t sequence{}; // Increments for each published record.
};
struct L76kStatistics
{
    // Cumulative since initialize(), including data rejected by the parser.
    std::uint32_t received_bytes{}, framed_sentences{}, checksum_valid_sentences{}, published_records{};
    std::uint32_t checksum_errors{}, malformed_sentences{}, overflows{}, unsupported_sentences{};
    // First bytes of the latest feed/read chunk, for baud/wiring diagnostics.
    std::array<std::uint8_t, 32> last_rx{};
    std::uint8_t last_rx_size{};
    // Latest rejected frames, including '$' and checksum, excluding CR/LF.
    // Empty until a rejection of the corresponding kind occurs.
    std::array<char, 257> last_malformed{}, last_unsupported{};
};

class L76k
{
public:
    explicit L76k(UartDevice &device) noexcept;
    L76k(const L76k &) = delete;
    L76k &operator=(const L76k &) = delete;
    [[nodiscard]] Status initialize();
    [[nodiscard]] Status deinitialize();
    [[nodiscard]] bool isInitialized() const noexcept;
    // Reads one chunk. busy=partial/ignored/bad sentences, timeout=no bytes.
    // Outputs are unchanged unless at least one complete known record is published.
    [[nodiscard]] Status read(L76kData &data, std::uint32_t timeout_ms = 100);
    // Feed arbitrary UART fragments; no allocations, resynchronizes on '$'.
    [[nodiscard]] Status feed(const std::uint8_t *data, std::size_t size);
    const L76kData &data() const noexcept;
    const L76kStatistics &statistics() const noexcept;
    // PCAS01: 4800/9600/19200/38400/57600/115200. Drains command at old speed,
    // switches host, then clears parser/data. No PCAS ACK exists: success means
    // transport success only. Confirm with read() at the new speed (BSP does so).
    // On TX/host errors the module speed may be uncertain; reinitialize at known speed.
    [[nodiscard]] Status setBaudrate(std::uint32_t baudrate, std::uint32_t timeout_ms = 100);
    std::uint32_t baudrate() const noexcept;

private:
    Status parseSentence();
    void resetData() noexcept;
    struct GsvAssembly
    {
        GsvData data;
        std::uint8_t total{}, next{};
    };
    UartDevice &device_;
    bool initialized_{};
    bool collecting_{};
    std::size_t length_{};
    std::array<char, 256> line_{};
    // Tokenize separately so rejection diagnostics retain the original frame.
    std::array<char, 256> token_line_{};
    L76kData data_{};
    L76kStatistics statistics_{};
    std::array<GsvAssembly, 3> gsv_pending_{};
};
}
