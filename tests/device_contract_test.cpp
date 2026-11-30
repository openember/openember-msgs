#include "openember/msgs/device/v1/device.pb.h"
#include <google/protobuf/descriptor.pb.h>
#include <google/protobuf/dynamic_message.h>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace d = openember::msgs::device::v1;
void Check(bool ok, const char *why) {
  if (!ok)
    throw std::runtime_error(why);
}
int main() {
  try {
    const char *names[] = {"header",  "device_id", "availability", "health",
                           "message", "metrics",   "properties"};
    const auto *descriptor = d::DeviceState::descriptor();
    google::protobuf::FileDescriptorProto old;
    old.set_name("legacy_device_state.proto");
    old.set_package("legacy_device");
    old.set_syntax("proto3");
    old.add_dependency(descriptor->file()->name());
    old.add_dependency(
        openember::msgs::common::v1::Header::descriptor()->file()->name());
    auto *legacy = old.add_message_type();
    legacy->set_name("DeviceState");
    for (int i = 0; i < 7; ++i) {
      auto *field = descriptor->FindFieldByNumber(i + 1);
      Check(field && field->name() == names[i], "legacy DeviceState changed");
      field->CopyTo(legacy->add_field());
    }
    google::protobuf::DescriptorPool pool(
        google::protobuf::DescriptorPool::generated_pool());
    auto *built = pool.BuildFile(old);
    Check(built, "legacy descriptor");
    google::protobuf::DynamicMessageFactory factory(&pool);
    std::unique_ptr<google::protobuf::Message> reader(
        factory.GetPrototype(built->message_type(0))->New());
    d::DeviceState state;
    state.set_device_id("imu0");
    state.set_availability(d::DEVICE_AVAILABILITY_ONLINE);
    state.set_observation_status_known(true);
    state.set_sample_observed(true);
    state.set_sample_valid(true);
    state.set_sample_sequence(12);
    state.set_owner_start_time_unix_ns(123456789);
    Check(reader->ParseFromString(state.SerializeAsString()),
          "old reader cannot parse new state");
    Check(reader->GetReflection()->GetString(
              *reader, built->message_type(0)->FindFieldByName("device_id")) ==
              "imu0",
          "old reader lost device id");
    d::DeviceState restored;
    Check(restored.ParseFromString(reader->SerializeAsString()) &&
              restored.sample_sequence() == 12,
          "unknown fields not preserved");
    d::DeviceState empty;
    Check(!empty.observation_status_known() && !empty.sample_valid(),
          "legacy omissions prove readiness");
    d::DeviceQueryResponse response;
    response.mutable_inventory()->set_configured(true);
    auto *check = response.mutable_inventory()->add_devices();
    check->set_module_id("uwb");
    check->set_state("not_installed");
    d::DeviceQueryResponse copy;
    Check(copy.ParseFromString(response.SerializeAsString()) &&
              copy.inventory().devices(0).state() == "not_installed",
          "inventory roundtrip");
    std::cout << "device contract: additive state evidence, legacy reader and "
                 "inventory roundtrip passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
