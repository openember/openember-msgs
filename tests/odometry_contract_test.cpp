#include "openember/msgs/navigation/v1/odometry.pb.h"

#include <google/protobuf/descriptor.pb.h>
#include <google/protobuf/dynamic_message.h>

#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace geometry = openember::msgs::geometry::v1;
namespace navigation = openember::msgs::navigation::v1;

void Check(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}

navigation::Odometry Sample() {
    navigation::Odometry sample;
    auto* metadata = sample.mutable_metadata();
    metadata->mutable_header()->set_sequence(100);
    metadata->mutable_header()->set_timestamp_unix_ns(2000);
    metadata->set_source_id("wheel");
    metadata->set_reference_session("reference-1");
    metadata->set_sequence(42);
    metadata->set_frame_id("odom");
    metadata->set_child_frame_id("base_link");
    metadata->set_sample_time_monotonic_ns(1234);
    metadata->set_sample_clock_domain("boot-1");
    metadata->set_sample_time_unix_ns(1990);
    metadata->set_stale_after_ms(500);
    auto* pose = sample.mutable_pose();
    pose->mutable_pose()->mutable_position_m()->set_x(2.5);
    pose->mutable_pose()->mutable_orientation()->set_w(1);
    pose->set_position_valid(true);
    pose->set_orientation_valid(true);
    pose->set_covariance_valid(true);
    auto* twist = sample.mutable_twist();
    // A present, explicitly valid zero vector is distinct from missing data.
    twist->mutable_twist()->mutable_linear_mps();
    twist->mutable_twist()->mutable_angular_radps()->set_z(.25);
    twist->set_linear_valid(true);
    twist->set_angular_valid(true);
    twist->set_covariance_valid(true);
    for (int i = 0; i < 36; ++i) {
        pose->add_covariance(i % 7 == 0 ? .5 : 0);
        twist->add_covariance(i % 7 == 0 ? .25 : 0);
    }
    // Symmetric cross terms must survive; the wire is not diagonal-only.
    pose->set_covariance(1, .125);
    pose->set_covariance(6, .125);
    sample.set_status(navigation::ODOMETRY_STATUS_PREDICTING);
    sample.set_configuration_revision("model-1");
    return sample;
}

void CheckSample(const navigation::Odometry& sample) {
    Check(sample.has_metadata() && sample.metadata().sequence() == 42 &&
              sample.metadata().header().sequence() == 100 &&
              sample.metadata().sample_time_monotonic_ns() == 1234 &&
              sample.metadata().sample_clock_domain() == "boot-1" &&
              sample.metadata().sample_time_unix_ns() == 1990 &&
              sample.metadata().header().timestamp_unix_ns() == 2000 &&
              sample.metadata().source_id() == "wheel" &&
              sample.metadata().reference_session() == "reference-1" &&
              sample.metadata().frame_id() == "odom" &&
              sample.metadata().child_frame_id() == "base_link" &&
              sample.metadata().stale_after_ms() == 500,
          "sample/publication metadata changed");
    Check(sample.pose().has_pose() && sample.pose().position_valid() &&
              sample.pose().orientation_valid() && sample.pose().covariance_valid() &&
              sample.pose().pose().position_m().x() == 2.5 &&
              sample.pose().pose().orientation().w() == 1 &&
              sample.pose().covariance_size() == 36 &&
              sample.pose().covariance(1) == .125 && sample.pose().covariance(6) == .125,
          "pose or full covariance lost");
    Check(sample.twist().linear_valid() && sample.twist().angular_valid() &&
              sample.twist().covariance_valid() && sample.twist().covariance_size() == 36 &&
              sample.twist().twist().has_linear_mps() &&
              sample.twist().twist().linear_mps().x() == 0 &&
              sample.twist().twist().angular_radps().z() == .25 &&
              sample.status() == navigation::ODOMETRY_STATUS_PREDICTING &&
              sample.configuration_revision() == "model-1",
          "twist presence or prediction status lost");
}

void LegacyCompatibility() {
    using Field = google::protobuf::FieldDescriptorProto;
    google::protobuf::FileDescriptorProto file;
    file.set_name("legacy_geometry_test.proto");
    file.set_package("legacy_geometry_test");
    file.set_syntax("proto3");
    file.add_dependency(openember::msgs::common::v1::Header::descriptor()->file()->name());
    const google::protobuf::Descriptor* descriptors[] = {
        geometry::Pose2D::descriptor(), geometry::Twist2D::descriptor()};
    const char* names[][5] = {{"header", "frame_id", "x", "y", "theta"},
                             {"header", "frame_id", "linear_x", "angular_z", nullptr}};
    for (int type = 0; type < 2; ++type) {
        auto* legacy = file.add_message_type();
        legacy->set_name(descriptors[type]->name());
        const int count = type == 0 ? 5 : 4;
        Check(descriptors[type]->field_count() == count, "legacy geometry field count changed");
        for (int index = 0; index < count; ++index) {
            const auto wire_type = index == 0 ? Field::TYPE_MESSAGE :
                                   index == 1 ? Field::TYPE_STRING : Field::TYPE_DOUBLE;
            const auto* current = descriptors[type]->FindFieldByNumber(index + 1);
            Check(current && current->name() == names[type][index] &&
                      static_cast<int>(current->type()) == wire_type && !current->is_repeated(),
                  "legacy geometry field number/name/type changed");
            auto* field = legacy->add_field();
            field->set_name(names[type][index]);
            field->set_number(index + 1);
            field->set_label(Field::LABEL_OPTIONAL);
            field->set_type(wire_type);
            if (index == 0) field->set_type_name(".openember.msgs.common.v1.Header");
        }
    }
    google::protobuf::DescriptorPool pool(google::protobuf::DescriptorPool::generated_pool());
    const auto* legacy_file = pool.BuildFile(file);
    Check(legacy_file != nullptr, "legacy descriptor failed");
    google::protobuf::DynamicMessageFactory factory(&pool);
    for (int type = 0; type < 2; ++type) {
        std::unique_ptr<google::protobuf::Message> legacy(
            factory.GetPrototype(legacy_file->message_type(type))->New());
        const auto* reflection = legacy->GetReflection();
        reflection->SetString(legacy.get(), legacy->GetDescriptor()->FindFieldByNumber(2), "world");
        reflection->SetDouble(legacy.get(), legacy->GetDescriptor()->FindFieldByNumber(3), 1.25);
        std::unique_ptr<google::protobuf::Message> current(
            google::protobuf::MessageFactory::generated_factory()->GetPrototype(descriptors[type])->New());
        Check(current->ParseFromString(legacy->SerializeAsString()), "new reader rejected old geometry");
        Check(current->GetReflection()->GetDouble(*current, descriptors[type]->FindFieldByNumber(3)) == 1.25,
              "old geometry value changed");
        Check(legacy->ParseFromString(current->SerializeAsString()) &&
                  reflection->GetString(*legacy, legacy->GetDescriptor()->FindFieldByNumber(2)) == "world",
              "old reader rejected new geometry");
    }
}

void Write(const std::string& path, const google::protobuf::Message& message) {
    std::ofstream output(path, std::ios::binary);
    Check(message.SerializeToOstream(&output), "fixture write failed");
}

int main(int argc, char** argv) {
    try {
        if (argc == 3 && std::string(argv[1]) == "--write-fixtures") {
            const std::string prefix = std::string(argv[2]) + "/";
            auto sample = Sample();
            Write(prefix + "cpp.bin", sample);
            sample.mutable_pose()->add_covariance(0);
            Write(prefix + "overflow.bin", sample);
            sample = Sample();
            sample.mutable_metadata()->set_source_id(std::string(64, 's'));
            Write(prefix + "string-overflow.bin", sample);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--check-nanopb") {
            std::ifstream input(argv[2], std::ios::binary);
            navigation::Odometry sample;
            Check(sample.ParseFromIstream(&input), "C++ rejected Nanopb wire");
            CheckSample(sample);
            return 0;
        }
        LegacyCompatibility();
        navigation::Odometry empty;
        Check(!empty.has_metadata() && !empty.has_pose() && !empty.has_twist() &&
                  empty.status() == navigation::ODOMETRY_STATUS_UNSPECIFIED,
              "default odometry gained tracking data");
        geometry::PoseWithCovariance pose;
        geometry::TwistWithCovariance twist;
        geometry::TransformStamped transform;
        Check(!pose.position_valid() && !pose.orientation_valid() && !pose.covariance_valid() &&
                  pose.covariance_size() == 0 && !twist.linear_valid() && !twist.angular_valid() &&
                  !twist.covariance_valid() && !transform.transform_valid() && !transform.is_static() &&
                  !transform.has_transform() && geometry::Quaternion().w() == 0,
              "missing/default geometry gained validity or identity");
        navigation::Odometry decoded;
        Check(decoded.ParseFromString(Sample().SerializeAsString()), "odometry decode failed");
        CheckSample(decoded);
        // Reset and republication context remain independently representable.
        auto reset = decoded;
        reset.mutable_metadata()->set_reference_session("reference-2");
        reset.mutable_metadata()->set_sequence(1);
        reset.mutable_metadata()->mutable_header()->set_sequence(101);
        Check(decoded.metadata().reference_session() != reset.metadata().reference_session() &&
                  reset.metadata().sample_time_monotonic_ns() == decoded.metadata().sample_time_monotonic_ns(),
              "reset epoch cannot be represented independently");
        *transform.mutable_metadata() = decoded.metadata();
        transform.mutable_transform()->mutable_translation_m()->set_x(2.5);
        transform.mutable_transform()->mutable_rotation()->set_w(1);
        transform.set_transform_valid(true);
        geometry::TransformStamped transform_copy;
        Check(transform_copy.ParseFromString(transform.SerializeAsString()) &&
                  transform_copy.transform_valid() && !transform_copy.is_static() &&
                  transform_copy.metadata().SerializeAsString() == decoded.metadata().SerializeAsString(),
              "dynamic transform lost shared sample context");
        transform.set_is_static(true);
        transform.mutable_metadata()->set_stale_after_ms(0);
        transform.set_configuration_revision("mount-1");
        Check(transform_copy.ParseFromString(transform.SerializeAsString()) && transform_copy.is_static() &&
                  transform_copy.configuration_revision() == "mount-1" &&
                  transform_copy.metadata().stale_after_ms() == 0,
              "explicit static transform lost configuration identity");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
