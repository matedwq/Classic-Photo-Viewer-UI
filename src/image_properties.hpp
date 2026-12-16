#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>
namespace cpv {
enum class PropertyField : unsigned {file_name,file_size,exact_bytes,format,codec,path,extension,resolution,megapixels,aspect_ratio,bit_depth,color_model,chroma,compression,alpha,profile,channels,stored_bits,source_resolution,dpi,orientation,scan,frame_count,duration,loops,page_count,primary_item,grid,codec_profile,color_range,color_matrix,gamma,color_primaries,transfer,coded_resolution,visible_resolution,chroma_location,software,copyright,file_created,file_modified,metadata_modified,make,model,iso,exposure,aperture,focal_length,lens_make,lens_model,exposure_bias,flash,white_balance,body_serial,firmware,lens_serial,owner,artist,lens_spec,focal_35,exposure_program,exposure_mode,metering,brightness,max_aperture,subject_distance,light_source,scene_capture,digital_zoom,contrast,saturation,sharpness,sensing_method,exif_version,flash_mode,flash_return,flash_function,red_eye,flash_energy,exposure_index,focal_plane_resolution,subject_distance_range,gain_control,custom_rendered,file_source,scene_type,interoperability_index,interoperability_version,gps_latitude,gps_longitude,gps_altitude,gps_direction,gps_track,gps_speed,gps_accuracy,gps_datum,gps_status,gps_mode,gps_dop,capture_date,digitized_date,gps_date,count};
enum class PropertyGroup : unsigned {file,image,camera};
struct PropertyRow {PropertyField field;std::string label,value;};
struct PropertySection {PropertyGroup group;std::string label;std::vector<PropertyRow> rows;};
// Values are UTF-8. Stable ordered fields, first valid source wins.
// Missing fields and empty groups are never rendered or copied.
class ImageProperties {
public:
    bool add(PropertyField field,std::string value);
    std::vector<PropertySection> sections() const;
    std::string copy_all() const;
private:
    std::array<std::string,static_cast<unsigned>(PropertyField::count)> values_{};
};
struct PropertyFile {
    std::string name,path,extension,created,modified;
    std::uint64_t size{};
};
std::string format_iec_size(std::uint64_t bytes);
// Explicit on-demand inspection of bytes from a successfully decoded source.
// Display dimensions supplied by caller before interactive rotation. No pixel
// decoding, checksum computation, filesystem I/O or automatic invocation.
ImageProperties inspect_image_properties(std::span<const std::uint8_t> bytes,
    const PropertyFile& file,std::uint32_t display_width,std::uint32_t display_height);
}
