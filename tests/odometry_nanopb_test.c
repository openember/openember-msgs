#include "openember/msgs/navigation/v1/odometry.pb.h"
#include <pb_decode.h>
#include <pb_encode.h>
#include <stdio.h>
#include <string.h>

static int decode(const char* directory, const char* filename,
                  openember_msgs_navigation_v1_Odometry* sample) {
    char path[4096];
    pb_byte_t bytes[8192];
    snprintf(path, sizeof(path), "%s/%s", directory, filename);
    FILE* file = fopen(path, "rb");
    if (!file) return -1;
    size_t count = fread(bytes, 1, sizeof(bytes), file);
    int failed = ferror(file) || !feof(file);
    fclose(file);
    if (failed) return -1;
    pb_istream_t input = pb_istream_from_buffer(bytes, count);
    return pb_decode(&input, openember_msgs_navigation_v1_Odometry_fields, sample) ? 1 : 0;
}

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    openember_msgs_navigation_v1_Odometry sample = openember_msgs_navigation_v1_Odometry_init_zero;
    _Static_assert(sizeof(sample.pose.covariance) / sizeof(double) == 36, "bounded pose covariance");
    _Static_assert(sizeof(sample.twist.covariance) / sizeof(double) == 36, "bounded twist covariance");
    _Static_assert(sizeof(sample.metadata.source_id) == 64, "bounded source id");
    _Static_assert(sizeof(sample.metadata.reference_session) == 128, "bounded reference session");
    _Static_assert(sizeof(sample.metadata.frame_id) == 64, "bounded frame id");
    _Static_assert(sizeof(sample.metadata.child_frame_id) == 64, "bounded child frame id");
    _Static_assert(sizeof(sample.metadata.sample_clock_domain) == 128, "bounded sample clock");
    _Static_assert(sizeof(sample.configuration_revision) == 128, "bounded configuration revision");
    if (sample.has_pose || sample.has_twist || sample.pose.position_valid || sample.pose.covariance_valid ||
        sample.status != openember_msgs_navigation_v1_OdometryStatus_ODOMETRY_STATUS_UNSPECIFIED) return 2;
    if (decode(argv[1], "cpp.bin", &sample) != 1) return 3;
    if (!sample.has_metadata || sample.metadata.sequence != 42 || sample.metadata.header.sequence != 100 ||
        strcmp(sample.metadata.frame_id, "odom") || strcmp(sample.metadata.child_frame_id, "base_link") ||
        !sample.pose.covariance_valid || sample.pose.covariance_count != 36 ||
        sample.pose.covariance[1] != .125 || sample.pose.covariance[6] != .125 ||
        !sample.twist.twist.has_linear_mps || !sample.twist.linear_valid ||
        sample.twist.twist.linear_mps.x != 0 || sample.twist.twist.angular_radps.z != .25) return 4;
    pb_byte_t bytes[8192];
    pb_ostream_t output = pb_ostream_from_buffer(bytes, sizeof(bytes));
    if (!pb_encode(&output, openember_msgs_navigation_v1_Odometry_fields, &sample)) return 5;
    char path[4096];
    snprintf(path, sizeof(path), "%s/nanopb.bin", argv[1]);
    FILE* file = fopen(path, "wb");
    if (!file) return 6;
    int failed = fwrite(bytes, 1, output.bytes_written, file) != output.bytes_written;
    if (fclose(file) || failed) return 7;
    // Standard Protobuf can send larger values; bounded C readers must reject them.
    if (decode(argv[1], "overflow.bin", &sample) != 0) return 8;
    if (decode(argv[1], "string-overflow.bin", &sample) != 0) return 9;
    openember_msgs_geometry_v1_TransformStamped transform = openember_msgs_geometry_v1_TransformStamped_init_zero;
    openember_msgs_geometry_v1_TransformStamped copy = openember_msgs_geometry_v1_TransformStamped_init_zero;
    if (transform.transform_valid || transform.is_static || transform.has_transform) return 10;
    transform.has_metadata = true;
    strcpy(transform.metadata.source_id, "mounting");
    strcpy(transform.metadata.reference_session, "mount-1");
    strcpy(transform.metadata.frame_id, "base_link");
    strcpy(transform.metadata.child_frame_id, "imu_link");
    transform.has_transform = true;
    transform.transform.has_translation_m = true;
    transform.transform.has_rotation = true;
    transform.transform.rotation.w = 1;
    transform.transform_valid = true;
    transform.is_static = true;
    strcpy(transform.configuration_revision, "mount-1");
    output = pb_ostream_from_buffer(bytes, sizeof(bytes));
    if (!pb_encode(&output, openember_msgs_geometry_v1_TransformStamped_fields, &transform)) return 11;
    pb_istream_t input = pb_istream_from_buffer(bytes, output.bytes_written);
    if (!pb_decode(&input, openember_msgs_geometry_v1_TransformStamped_fields, &copy) ||
        !copy.transform_valid || !copy.is_static || copy.transform.rotation.w != 1 ||
        strcmp(copy.metadata.child_frame_id, "imu_link") || copy.metadata.stale_after_ms != 0) return 12;
    puts("odometry C++/Nanopb interoperability and bounds passed");
    return 0;
}
