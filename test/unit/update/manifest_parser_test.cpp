#include "hydro/update/manifest_parser.hpp"

#include <cstring>

#include "test_framework.h"

namespace {

const char kManifest[] =
    "{\"manifest_version\":1,\"product\":\"hydro-controller\","
    "\"model\":\"Piranha ESP32 v2\",\"hardware_revision\":\"v2\","
    "\"firmware_version\":\"0.1.2\",\"web_version\":\"0.2.1\","
    "\"image_size\":4,\"sha256\":"
    "\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
    "\"update_protocol_version\":1,\"min_allowed_firmware_version\":\"0.1.0\","
    "\"release_tag\":\"controller-v0.1.2\"}";

}  // namespace

HYDRO_TEST(ManifestParser, validControllerManifest_copiesCanonicalBytes) {
  hydro::update::UpdateManifest manifest{};

  HYDRO_CHECK(hydro::update::parseControllerManifest(kManifest, "signature", manifest));
  HYDRO_CHECK_STREQ(manifest.product, "hydro-controller");
  HYDRO_CHECK_STREQ(manifest.firmware_version, "0.1.2");
  HYDRO_CHECK_EQ(manifest.image_size, 4);
  HYDRO_CHECK_STREQ(manifest.canonical_json, kManifest);
  HYDRO_CHECK_STREQ(manifest.signature_base64, "signature");
}

HYDRO_TEST(ManifestParser, wrongProduct_missingField_andOversizedInput_areRejected) {
  hydro::update::UpdateManifest manifest{};
  char wrong_product[sizeof(kManifest)] = {};
  std::memcpy(wrong_product, kManifest, sizeof(wrong_product) - 1U);
  wrong_product[sizeof(wrong_product) - 1U] = '\0';
  char* product = std::strstr(wrong_product, "hydro-controller");
  HYDRO_CHECK(product != nullptr);
  std::memcpy(product, "other-product___", 16);
  HYDRO_CHECK(!hydro::update::parseControllerManifest(wrong_product, "signature", manifest));

  const char missing[] = "{\"manifest_version\":1}";
  HYDRO_CHECK(!hydro::update::parseControllerManifest(missing, "signature", manifest));

  char oversized[hydro::update::kCanonicalManifestLength + 1U] = {};
  std::memset(oversized, 'x', sizeof(oversized) - 1U);
  HYDRO_CHECK(!hydro::update::parseControllerManifest(oversized, "signature", manifest));
}