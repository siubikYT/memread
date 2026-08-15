#include <imtui/imtui-impl-ncurses.h>
#include <imtui/imtui.h>
#include <imgui/imgui.h>

#include <asm-generic/types.h>
#include <linux/ioctl.h>

#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <stdexcept>
#include <string>
#include <vector>
#include <format>
#include <string>
#include <cstring>
#include <cerrno>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstdint>

#define MAX_BUFFER_SIZE 8192

struct mem_read_request {
  __u32 pid;
  __u32 reserved;

  __u64 address;
  __u64 size;

  __u64 buffer;
};



#define MEMREADER_IOC_READ_MEM  _IOWR('M', 1, struct mem_read_request)

enum class ScanType {
  UInt8,
  UInt16,
  UInt32,
  UInt64,

  Int8,
  Int16,
  Int32,
  Int64,

  Char,
  Float,
  Double
};

struct Scan {
  std::vector<std::uint8_t> buffer;
  std::uint64_t address;
  ScanType type;
};



static const char* ScanTypeName(ScanType type)
{
    switch (type) {
        case ScanType::UInt8:  return "uint8_t";
        case ScanType::UInt16: return "uint16_t";
        case ScanType::UInt32: return "uint32_t";
        case ScanType::UInt64: return "uint64_t";

        case ScanType::Int8:   return "int8_t";
        case ScanType::Int16:  return "int16_t";
        case ScanType::Int32:  return "int32_t";
        case ScanType::Int64:  return "int64_t";

        case ScanType::Char:   return "char";
        case ScanType::Float:  return "float";
        case ScanType::Double: return "double";
    }

    return "unknown";
}

template <typename T>
T ReadValue(const std::vector<std::uint8_t>& buffer, size_t offset) {
  T value{};

  if (offset + sizeof(T) > buffer.size()) {
    return value;
  }

  std::memcpy(&value, buffer.data() + offset, sizeof(T));
  return value;
}

static size_t ScanTypeSize(ScanType type)
{
    switch (type) {
        case ScanType::UInt8:
        case ScanType::Int8:
        case ScanType::Char:
            return 1;

        case ScanType::UInt16:
        case ScanType::Int16:
            return 2;

        case ScanType::UInt32:
        case ScanType::Int32:
        case ScanType::Float:
            return 4;

        case ScanType::UInt64:
        case ScanType::Int64:
        case ScanType::Double:
            return 8;
    }

    return 1;
}

static std::string FormatValue(
    const std::vector<std::uint8_t>& buffer,
    size_t offset,
    ScanType type)
{
    switch (type) {
        case ScanType::UInt8:
            return std::format(
                "{}",
                ReadValue<std::uint8_t>(buffer, offset)
            );

        case ScanType::UInt16:
            return std::format(
                "{}",
                ReadValue<std::uint16_t>(buffer, offset)
            );

        case ScanType::UInt32:
            return std::format(
                "{}",
                ReadValue<std::uint32_t>(buffer, offset)
            );

        case ScanType::UInt64:
            return std::format(
                "{}",
                ReadValue<std::uint64_t>(buffer, offset)
            );

        case ScanType::Int8:
            return std::format(
                "{}",
                ReadValue<std::int8_t>(buffer, offset)
            );

        case ScanType::Int16:
            return std::format(
                "{}",
                ReadValue<std::int16_t>(buffer, offset)
            );

        case ScanType::Int32:
            return std::format(
                "{}",
                ReadValue<std::int32_t>(buffer, offset)
            );

        case ScanType::Int64:
            return std::format(
                "{}",
                ReadValue<std::int64_t>(buffer, offset)
            );

        case ScanType::Char: {
            char c = ReadValue<char>(buffer, offset);

            if (c >= 32 && c <= 126) {
                return std::format("'{}'", c);
            }

            return std::format(
                "0x{:02X}",
                static_cast<unsigned char>(c)
            );
        }

        case ScanType::Float:
            return std::format(
                "{:.6g}",
                ReadValue<float>(buffer, offset)
            );

        case ScanType::Double:
            return std::format(
                "{:.12g}",
                ReadValue<double>(buffer, offset)
            );
    }

    return "?";
}

static std::string FormatBytes(
    const std::vector<std::uint8_t>& buffer,
    size_t offset,
    size_t width)
{
    std::string result;

    for (size_t i = 0; i < width; ++i) {
        if (offset + i >= buffer.size())
            break;

        if (!result.empty())
            result += ' ';

        result += std::format(
            "{:02X}",
            buffer[offset + i]
        );
    }

    return result;
}

static void TypedDump(
    const Scan& scan,
    ScanType type)
{
    const size_t width = ScanTypeSize(type);

    if (width == 0)
        return;

    ImGui::Text(
        "Address          Bytes                 %-12s",
        ScanTypeName(type)
    );

    ImGui::Separator();

    for (size_t offset = 0;
         offset + width <= scan.buffer.size();
         offset += width)
    {
        const std::uint64_t address =
            scan.address + offset;

        const std::string bytes =
            FormatBytes(scan.buffer, offset, width);

        const std::string value =
            FormatValue(scan.buffer, offset, type);

        ImGui::Text(
            "0x%016llX   %-21s %s",
            static_cast<unsigned long long>(address),
            bytes.c_str(),
            value.c_str()
        );
    }
}


int main() {
  int mem_reader = open("/dev/memreader", O_RDWR);

  if (mem_reader == -1) {
    perror("open /dev/memreader");
    return 1;
  }

  ImGui::CreateContext();
  auto screen = ImTui_ImplNcurses_Init(true, 165);
  ImTui_ImplText_Init();

  int nframes = 0;
  float fval = 1.23f;

  std::vector<struct Scan> scan_bufs;

  char pid_buf[32] = {0};
  char addr_buf[32] = {0};
  char size_buf[32] = {0};

  const char* Error = nullptr;

  int selected_scan_type = 0;

  static const char* scan_type_names[] = {
      "uint8_t",
      "uint16_t",
      "uint32_t",
      "uint64_t",

      "int8_t",
      "int16_t",
      "int32_t",
      "int64_t",

      "char",
      "float",
      "double"
  };

  while (true) {
    ImTui_ImplNcurses_NewFrame();
    ImTui_ImplText_NewFrame();

    ImGui::NewFrame();

    ImGui::SetNextWindowPos(ImVec2(4, 4), ImGuiCond_Once);
    ImGui::SetNextWindowSize(ImVec2(50.0, 10.0), ImGuiCond_Once);
    ImGui::Begin("Information");
    ImGui::Text("memread V0.1.0");
    ImGui::Text("https://memread.net");
    ImGui::Text("Mouse Pos : x = %g, y = %g", ImGui::GetIO().MousePos.x, ImGui::GetIO().MousePos.y);
    ImGui::Text("Time per frame %.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
    ImGui::Text("%s", "");
    if (ImGui::Button("Exit program", { ImGui::GetContentRegionAvail().x, 2 })) {
      break;
    }

    ImGui::End();
    


    ImGui::SetNextWindowPos(ImVec2(4, 16), ImGuiCond_Once);
    ImGui::SetNextWindowSize(ImVec2(50.0, 10.0), ImGuiCond_Once);
    ImGui::Begin("Scanner");
    ImGui::Text("Fill in the inputs and press 'Scan'");
    ImGui::InputTextWithHint("PID:", "ex. 1234", pid_buf, sizeof(pid_buf));
    ImGui::InputTextWithHint("Address:", "ex. 0x12345678", addr_buf, sizeof(addr_buf));
    ImGui::InputTextWithHint("Read Length:", "ex. 1024 (bytes)", size_buf, sizeof(size_buf));
    ImGui::Text("Scan type:");

    ImGui::Combo(
        "##ScanType",
        &selected_scan_type,
        scan_type_names,
        IM_ARRAYSIZE(scan_type_names)
    );

    ImGui::Text("%s", "");

    if (ImGui::Button("Scan", {ImGui::GetContentRegionAvail().x, 2})) {
      __u32 i_pid;
      __u64 i_addr;
      __u64 i_size;

      Error = nullptr; 

      try {
          i_pid = std::stoul(pid_buf, nullptr, 10);
      } catch (const std::invalid_argument&) {
          Error = "Invalid PID";
      } catch (const std::out_of_range&) {
          Error = "PID is out of range";
      }

      if (!Error) {
          try {
              i_addr = std::stoull(addr_buf, nullptr, 16);
          } catch (const std::invalid_argument&) {
              Error = "Invalid address";
          } catch (const std::out_of_range&) {
              Error = "Address is out of range";
          }
      }

      if (!Error) {
          try {
              i_size = std::stoull(size_buf, nullptr, 10);
          } catch (const std::invalid_argument&) {
              Error = "Invalid size";
          } catch (const std::out_of_range&) {
              Error = "Size is out of range";
          }
      }

      if (!Error) {
        std::vector<std::uint8_t> read_buffer(i_size);
  
        mem_read_request req = {0};
        req.pid = i_pid;
        req.address = i_addr;
        req.size = i_size;
        req.buffer = reinterpret_cast<__u64>(read_buffer.data());

        if (ioctl(mem_reader, MEMREADER_IOC_READ_MEM, &req) < 0) {
          static std::string ioctl_error;

          ioctl_error = std::format("ioctl failed: {}", std::strerror(errno));

          Error = ioctl_error.c_str();
        } else {
          scan_bufs.push_back({std::move(read_buffer), i_addr, static_cast<ScanType>(selected_scan_type)});
        }
      }
    }

    if (Error) {
      ImGui::Text("%s", Error);
    }

    ImGui::End();


    ImGui::SetNextWindowPos(ImVec2(4, 28), ImGuiCond_Once);
    ImGui::SetNextWindowSize(ImVec2(82, 24), ImGuiCond_Once);
    ImGui::Begin("Scans");

    if (ImGui::BeginTabBar("ScanTabs")) {
    for (size_t i = 0; i < scan_bufs.size();) {
        bool open = true;

        std::string tab_name = std::format("Scan #{}", i + 1);

        if (ImGui::BeginTabItem(tab_name.c_str(), &open)) {
            ImGui::BeginChild(
                std::format("ScanScroll{}", i).c_str(),
                ImVec2(0, 0),
                true,
                ImGuiWindowFlags_AlwaysVerticalScrollbar
            );

            TypedDump(scan_bufs[i], scan_bufs[i].type); 

            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (!open) {
            scan_bufs.erase(scan_bufs.begin() + i);

        } else {
            ++i;
        }
    }

    ImGui::EndTabBar();
}
 

    ImGui::End();

    ImGui::Render();

    ImTui_ImplText_RenderDrawData(ImGui::GetDrawData(), screen);
    ImTui_ImplNcurses_DrawScreen();
  }

  while (!scan_bufs.empty()) {
    scan_bufs.pop_back();
  }

  ImTui_ImplText_Shutdown();
  ImTui_ImplNcurses_Shutdown();

  return 0;
}
