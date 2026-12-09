/*
 * (C) Copyright IBM Deutschland GmbH 2021, 2026
 * (C) Copyright IBM Corp. 2021, 2026
 *
 * non-exclusively licensed to gematik GmbH
 */

#include <gtest/gtest.h>// should be first or FRIEND_TEST would not work

#include "shared/tsl/TslManager.hxx"
#include "shared/crypto/Certificate.hxx"
#include "shared/crypto/EllipticCurveUtils.hxx"
#include "shared/model/Timestamp.hxx"
#include "shared/tsl/OcspHelper.hxx"
#include "shared/tsl/TrustStore.hxx"
#include "shared/tsl/TslService.hxx"
#include "shared/tsl/error/TslError.hxx"
#include "shared/util/Environment.hxx"
#include "shared/util/FileHelper.hxx"
#include "shared/util/Hash.hxx"
#include "mock/tsl/MockOcsp.hxx"
#include "mock/tsl/UrlRequestSenderMock.hxx"
#include "test/erp/pc/CFdSigErpTestHelper.hxx"
#include "test/erp/tsl/TslTestHelper.hxx"
#include "test/util/EnvironmentVariableGuard.hxx"
#include "test/util/ResourceManager.hxx"
#include "test/util/StaticData.hxx"

#include <openssl/x509v3.h>
#include <span>
#include <test_config.h>
#include <unordered_set>


namespace
{
    const std::unordered_set<std::string> expectedCertificates =
    {
        "C=DE, O=ESS TEST-ONLY - NOT-VALID, CN=SGD1-ESS",
        "C=DE, O=D-TRUST TEST-ONLY - NOT-VALID, CN=SGD2-RU",
        "C=DE, O=D-TRUST TEST-ONLY - NOT-VALID, CN=SGD2-TU",
        "C=DE, O=gematik GmbH TEST-ONLY - NOT-VALID, CN=SGD1-Aktor",
        "C=DE, O=gematik GmbH TEST-ONLY - NOT-VALID, CN=SGD2-Aktor",
        "C=DE, O=gematik NOT-VALID, CN=ehca OCSP Signer 3 TEST-ONLY",
        "C=DE, O=D-Trust TEST-ONLY - NOT-VALID, CN=SGD2-Zentral Test",
        "C=DE, O=arvato Systems GmbH NOT-VALID, CN=GEM.CRL8 TEST-ONLY",
        "C=DE, O=arvato Systems GmbH NOT-VALID, CN=GEM.CRL9 TEST-ONLY",
        "C=DE, O=medisign GmbH NOT-VALID, CN=MESIG.HBA.OCSP2 TEST-ONLY",
        "C=DE, O=gematik NOT-VALID, CN=ehca OCSP Signer 5 ecc TEST-ONLY",
        "C=DE, O=medisign GmbH NOT-VALID, CN=MESIG.SMCB.OCSP1 TEST-ONLY",
        "C=DE, O=kubus IT NOT-VALID, CN=kubus IT OCSP Signer 4 TEST-ONLY",
        "C=DE, O=kubus IT NOT-VALID, CN=kubus IT OCSP Signer 5 TEST-ONLY",
        "C=DE, O=D-Trust TEST-ONLY - NOT-VALID, CN=SGD2-Zentral Referenz",
        "C=DE, O=achelos GmbH NOT-VALID, CN=achelos.crl-signer01 TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, CN=egk.ocsp.telematik-test TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, CN=hba.ocsp.telematik-test TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, CN=vpn.ocsp.telematik-test TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, CN=komp.ocsp.telematik-test TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, CN=smcb.ocsp.telematik-test TEST-ONLY",
        "C=DE, O=CGM TEST-ONLY - NOT-VALID, CN=sgd1-1.cgm.epa.telematik-test-hsm",
        "C=DE, O=CGM TEST-ONLY - NOT-VALID, CN=sgd1-2.cgm.epa.telematik-test-hsm",
        "C=DE, O=arvato Systems GmbH NOT-VALID, CN=TSL-CA OCSP-Signer4 TEST-ONLY",
        "C=DE, O=arvato Systems GmbH NOT-VALID, CN=TSL-CA OCSP-Signer7 TEST-ONLY",
        "C=DE, O=arvato Systems GmbH NOT-VALID, CN=TSL-CA OCSP-Signer8 TEST-ONLY",
        "C=DE, O=IBM GmbH TU TEST-ONLY - NOT-VALID, CN=SGD1-IBM C.SGD-HSM.AUT TU",
        "C=DE, O=D-Trust GmbH NOT-VALID, CN=D-Trust.HBA-CA3-OCSP-Signer TEST-ONLY",
        "C=DE, O=D-Trust GmbH NOT-VALID, CN=D-Trust.SMCB-CA3-OCSP-Signer TEST-ONLY",
        "C=DE, O=arvato Systems GmbH NOT-VALID, CN=Komp-PKI OCSP-Signer4 TEST-ONLY",
        "C=DE, O=arvato Systems GmbH NOT-VALID, CN=Komp-PKI OCSP-Signer7 TEST-ONLY",
        R"(CN=DEMDS CA f\C3\BCr \C3\84rzte 4:PN, OU=Testumgebung, O=medisign GmbH, C=DE)",
        "C=DE, O=IBM GmbH TEST-ONLY - NOT-VALID, CN=SGD1-IBM C.SGD-HSM.AUT TEST_ONLY",
        "C=DE, O=ITSG GmbH TEST-ONLY - NOT-VALID, CN=SGD1-itsg.epa.telematik-test-Sig",
        "C=DE, O=BITMARCK Technik GmbH TEST-ONLY - NOT-VALID, CN=SGD1-EPA-RU-BITMARCK",
        "C=DE, O=BITMARCK Technik GmbH TEST-ONLY - NOT-VALID, CN=SGD1-EPA-TU-BITMARCK",
        R"(C=DE, O=medisign GmbH, OU=Testumgebung, CN=DEMDS CA f\C3\BCr Zahn\C3\A4rzte2:PN)",
        "C=DE, O=dgnservice GmbH, OU=Testumgebung, CN=dgnservice OCSP 7 Type A:PN",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP1 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP2 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP3 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP4 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP5 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP6 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP7 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP8 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP9 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.HBA-OCSP3 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.HBA-OCSP4 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH TEST-ONLY - NOT-VALID, CN=SGD1-AOK65-1",
        "C=DE, O=CompuGroup Medical Deutschland AG TEST-ONLY - NOT-VALID, CN=SGD1-EPA-01",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, CN=BITMARCK.EGK-OCSP_SIGNER_5 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, CN=BITMARCK.EGK-OCSP_SIGNER_8 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP10 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP11 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP12 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP13 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP14 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP15 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP16 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP17 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP18 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.SMCB-OCSP3 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.SMCB-OCSP4 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, CN=BITMARCK.EGK-OCSP_SIGNER_11 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, CN=BITMARCK.EGK-OCSP_SIGNER_15 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, CN=BITMARCK.EGK-OCSP_SIGNER_16 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, CN=BITMARCK.EGK-OCSP_SIGNER_20 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, CN=BITMARCK.EGK-OCSP_SIGNER_21 TEST-ONLY",
        "C=DE, O=ITSG GmbH TEST-ONLY - NOT-VALID, CN=SGD1-test.itsg.epa.telematik-test-Sig",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP201 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP202 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP203 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, CN=BITMARCK.EGK-OCSP_SIGNER_CA6 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, CN=BITMARCK.EGK-OCSP_SIGNER_CA9 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.EGK-OCSP-Signer4 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.EGK-OCSP-Signer5 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.EGK-OCSP-Signer7 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.HBA-OCSP-Signer1 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.HBA-OCSP-Signer3 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.SMCB-OCSP-Signer1 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.SMCB-OCSP-Signer2 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.SMCB-OCSP-Signer3 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-ALVI-OCSP1 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-ALVI-OCSP2 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-ALVI-OCSP3 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-ALVI-OCSP4 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.HBA-OCSP-Signer1-1 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.HBA-OCSP-Signer2-1 TEST-ONLY",
        R"(CN=DEMDS CA f\C3\BCr Psychotherapeuten 2:PN, OU=Testumgebung, O=medisign GmbH, C=DE)",
        "C=DE, O=T-Systems International GmbH NOT-VALID, CN=TSYSI.EGK-CA5-OCSP-Signer TEST-ONLY",
        "C=DE, O=BITMARCK TECHNIK GMBH TEST-ONLY - NOT-VALID, serialNumber=001, CN=SGD1-EPA-RU-BITMARCK",
        "C=DE, O=BITMARCK TECHNIK GMBH TEST-ONLY - NOT-VALID, serialNumber=001, CN=SGD1-EPA-TU-BITMARCK",
        "C=DE, O=BITMARCK TECHNIK GMBH TEST-ONLY - NOT-VALID, serialNumber=002, CN=SGD1-EPA-RU-BITMARCK",
        "C=DE, O=BITMARCK TECHNIK GMBH TEST-ONLY - NOT-VALID, serialNumber=002, CN=SGD1-EPA-TU-BITMARCK",
        "C=DE, O=Deutsche Telekom Security GmbH - G2 Los 3 NOT-VALID, CN=TSYSI.HBA-OCSP-Signer4 TEST-ONLY",
        "C=DE, O=Deutsche Telekom Security GmbH - G2 Los 3 NOT-VALID, CN=TSYSI.SMCB-OCSP-Signer4 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=TSL-Signer-CA der Telematikinfrastruktur, CN=GEM.TSL-CA28 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA3 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA8 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA10 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA24 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA27 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA28 TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=ACHELOS.KOMP-CA21 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=GEM.HBA-CA8 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=GEM.HBA-CA13 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=GEM.HBA-CA24 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=VPN-Zugangsdienst-CA der Telematikinfrastruktur, CN=GEM.VPNK-CA3 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=VPN-Zugangsdienst-CA der Telematikinfrastruktur, CN=GEM.VPNK-CA27 TEST-ONLY",
        "C=DE, O=medisign GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=MESIG.HBA-CA1 TEST-ONLY",
        "C=DE, O=D-Trust GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=D-Trust.HBA-CA2 TEST-ONLY",
        "C=DE, O=D-Trust GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=D-Trust.HBA-CA3 TEST-ONLY",
        "CN=ACLOS.HBA-CA015 TEST-ONLY, OU=Heilberufsausweis-CA der Telematikinfrastruktur, O=achelos GmbH NOT-VALID, C=DE",
        "C=DE, O=achelos GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=ACHELOS.HBA-CA21 TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, OU=VPN-Zugangsdienst-CA der Telematikinfrastruktur, CN=ACHELOS.VPNK-CA21 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, OU=Trust Center Deutsche Telekom, CN=T-Systems eGK Test-CA 4 TEST-ONLY",
        "C=DE, CN=GEM.EGK-CA08 TEST-ONLY, O=gematik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=GEM.EGK-CA10 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=GEM.EGK-CA24 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=GEM.EGK-CA32 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=GEM.EGK-CA33 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=GEM.EGK-ALVI-CA10 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=GEM.EGK-ALVI-CA33 TEST-ONLY",
        "C=DE, O=kubus IT GbR NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=KUBUS.EGK-CA2 TEST-ONLY",
        "C=DE, O=kubus IT GbR NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=KUBUS.EGK-CA3 TEST-ONLY",
        "C=DE, O=kubus IT GbR NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=KUBUS.EGK-CA4 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=GEM.SMCB-CA8 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=GEM.SMCB-CA9 TEST-ONLY",
        "CN=ACLOS.EGK-CA015 TEST-ONLY, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, O=achelos GmbH NOT-VALID, C=DE",
        "C=DE, O=achelos GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ACHELOS.EGK-CA21 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=GEM.SMCB-CA24 TEST-ONLY",
        "C=DE, O=kubus IT GbR NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=kubus IT.EGK-CA1 TEST-ONLY",
        "C=DE, O=medisign GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=MESIG.SMCB-CA1 TEST-ONLY",
        "C=DE, O=D-Trust GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=D-Trust.SMCB-CA2 TEST-ONLY",
        "C=DE, O=D-Trust GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=D-Trust.SMCB-CA3 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=ATOS.HBA-CA3 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=ATOS.HBA-CA4 TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=ACHELOS.SMCB-CA21 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=BITMARCK.EGK-CA5 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=BITMARCK.EGK-CA6 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=BITMARCK.EGK-CA8 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=BITMARCK.EGK-CA9 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=BITMARCK.EGK-CA11 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=BITMARCK.EGK-CA15 TEST-ONLY",
        "C=DE, O=BITMARCK Technik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=BITMARCK.EGK-CA16 TEST-ONLY",
        "C=DE, O=BITMARCK TECHNIK GMBH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=BITMARCK.EGK-ALVI-CA20 TEST-ONLY",
        "C=DE, O=BITMARCK TECHNIK GMBH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=BITMARCK.EGK-ALVI-CA21 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH - G2 Los 3 NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=TSYSI.HBA-CA1 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH - G2 Los 3 NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=TSYSI.HBA-CA2 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH - G2 Los 3 NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=TSYSI.HBA-CA3 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=TSYSI.EGK-CA2 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=TSYSI.EGK-CA3 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=TSYSI.EGK-CA4 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=TSYSI.EGK-CA5 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=TSYSI.EGK-CA7 TEST-ONLY",
        "C=DE, O=Deutsche Telekom Security GmbH - G2 Los 3 NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=TSYSI.HBA-CA4 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA1 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA2 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA4 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA5 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA6 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA7 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA8 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA9 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=ATOS.EGK-ALVI-CA1 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=ATOS.EGK-ALVI-CA2 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=ATOS.EGK-ALVI-CA3 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=ATOS.EGK-ALVI-CA4 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA10 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA11 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA12 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA13 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA14 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA15 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA16 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA17 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA18 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA201 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA202 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA203 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=ATOS.SMCB-CA3 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=ATOS.SMCB-CA4 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH - G2 Los 3 NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=TSYSI.SMCB-CA1 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH - G2 Los 3 NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=TSYSI.SMCB-CA2 TEST-ONLY",
        "C=DE, O=T-Systems International GmbH - G2 Los 3 NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=TSYSI.SMCB-CA3 TEST-ONLY",
        "C=DE, O=Deutsche Telekom Security GmbH - G2 Los 3 NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=TSYSI.SMCB-CA4 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, serialNumber=00000-0001000000, CN=ATOS.EGK-CA3 TEST-ONLY",
        "CN=ACLOS.SMCB-CA015 TEST-ONLY, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, O=achelos GmbH NOT-VALID, C=DE",
        "C=DE, O=D-Trust GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=D-Trust.HBA-CA5 TEST-ONLY",
        "C=DE, O=D-Trust GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=D-Trust.SMCB-CA5 TEST-ONLY",
        "C=DE, O=ITSG GmbH TEST-ONLY - NOT-VALID, CN=SGD1-ITSG-RU2",
        "C=DE, O=D-Trust GmbH NOT-VALID, CN=D-Trust.HBA-CA5-OCSP-Signer TEST-ONLY",
        "C=DE, O=D-Trust GmbH NOT-VALID, CN=D-Trust.SMCB-CA5-OCSP-Signer TEST-ONLY",
        "C=DE, O=IBM TEST-ONLY - NOT-VALID, serialNumber=10001-S, CN=SGD1-IBM C.SGD-HSM.AUT RU2 TEST_ONLY",
        "C=DE, O=BITMARCK TECHNIK GMBH TEST-ONLY - NOT-VALID, CN=SGD1-EPA-QT-BITMARCK",
        "C=DE, O=BITMARCK TECHNIK GMBH TEST-ONLY - NOT-VALID, CN=SGD1-EPA-RT-BITMARCK",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA50 TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=ACHELOS.EGK-ALVI-CA20 TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=ACHELOS.EGK-ALVI-CA21 TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, OU=Fachanwendungsspezifischer Dienst-CA der Telematikinfrastruktur, CN=ACLOS.FD-CA1 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP19 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP20 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP204 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP205 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA19 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA20 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA204 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA205 TEST-ONLY",
        // The following certificate is explicitly inserted by test to allow to manipulate ocsp response validation
        R"(C=DE, O=gematik Musterkasse1GKVNOT-VALID, OU=999567890, OU=X110506918, SN=D\C3\A5mmer-Meningham, GN=Sam, title=Dr., CN=Dr. Sam D\C3\A5mmer-MeninghamTEST-ONLY)",
        "C=DE, O=medisign GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=MESIG.HBA-CA10 TEST-ONLY",
        "C=DE, O=medisign GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=MESIG.SMCB-CA10 TEST-ONLY",
        "C=DE, O=arvato Systems GmbH NOT-VALID, CN=GEM.CRL7 TEST-ONLY",
        "C=DE, O=BITMARCK TECHNIK GMBH TEST-ONLY - NOT-VALID, CN=SGD1-EPA-TT-BITMARCK-01",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP21 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, CN=ATOS.EGK-OCSP22 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA21 TEST-ONLY",
        "C=DE, O=Atos Information Technology GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=ATOS.EGK-CA22 TEST-ONLY",
        "C=DE, O=medisign GmbH NOT-VALID, CN=MESIG.HBA-OCSP10 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=GEM.HBA-CA14 TEST-ONLY",
        "C=DE, O=BITMARCK TECHNIK GMBH TEST-ONLY - NOT-VALID, CN=SGD1-EPA-QU-BITMARCK",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA41 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA51 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=GEM.HBA-CA41 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Heilberufsausweis-CA der Telematikinfrastruktur, CN=GEM.HBA-CA51 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=VPN-Zugangsdienst-CA der Telematikinfrastruktur, CN=GEM.VPNK-CA28 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=VPN-Zugangsdienst-CA der Telematikinfrastruktur, CN=GEM.VPNK-CA41 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=VPN-Zugangsdienst-CA der Telematikinfrastruktur, CN=GEM.VPNK-CA50 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=VPN-Zugangsdienst-CA der Telematikinfrastruktur, CN=GEM.VPNK-CA51 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=GEM.EGK-CA41 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Elektronische Gesundheitskarte-CA der Telematikinfrastruktur, CN=GEM.EGK-CA51 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=GEM.EGK-ALVI-CA41 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=eGK alternative Vers-Ident-CA der Telematikinfrastruktur, CN=GEM.EGK-ALVI-CA51 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=GEM.SMCB-CA41 TEST-ONLY",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Institution des Gesundheitswesens-CA der Telematikinfrastruktur, CN=GEM.SMCB-CA51 TEST-ONLY",
        "C=DE, O=achelos GmbH NOT-VALID, OU=Fachanwendungsspezifischer Dienst-CA der Telematikinfrastruktur, CN=ACLOS.FD-CA4 TEST-ONLY",
        // The following certificate is inserted in TSL and is used as TSL-Signer-CA of the Test-TSLs
        "C=DE, ST=Berlin, L=Berlin, O=Example Inc., OU=IT, CN=Example Inc. Sub CA EC 1",
        "C=DE, ST=Berlin, L=Berlin, O=Example Inc., OU=IT, CN=BNA signer",
        "C=DE, O=Pseudo Federal Network Agency, CN=Pseudo German Trusted List Signer 4",
        "CN=Pseudo German Trusted List Signer 11, O=Pseudo Federal Network Agency, C=DE",
        "CN=Pseudo German Trusted List Signer 10, O=Pseudo Federal Network Agency, C=DE",
        "CN=Pseudo German Trusted List Signer 9, O=Pseudo Federal Network Agency, C=DE",
        "C=DE, O=gematik GmbH NOT-VALID, OU=Komponenten-CA der Telematikinfrastruktur, CN=GEM.KOMP-CA57 TEST-ONLY",
    };
}


class TslManagerTest : public testing::Test
{
public:
    std::unique_ptr<EnvironmentVariableGuard> mCaDerPathGuard;

    void SetUp() override
    {
        mCaDerPathGuard = std::make_unique<EnvironmentVariableGuard>(
            "ERP_TSL_INITIAL_CA_DER_PATH",
            ResourceManager::getAbsoluteFilename("test/generated_pki/sub_ca1_ec/ca.der"));
        testing::internal::CaptureStderr();
    }

    void TearDown() override
    {
        std::string output = testing::internal::GetCapturedStderr();
        EXPECT_FALSE(output.empty());
        EXPECT_EQ(output.find("wrong hash"), std::string::npos);
        EXPECT_EQ(output.find("not a valid hex string"), std::string::npos);
        mCaDerPathGuard.reset();
    }

    void validateTslStore(X509Store& store) //NOLINT(readability-function-cognitive-complexity)
    {
        ASSERT_NE(nullptr, store.getStore());

        STACK_OF(X509_OBJECT) *objects =
            X509_STORE_get0_objects(store.getStore());
        ASSERT_NE(nullptr, objects);

        int objectsCount = sk_X509_OBJECT_num(objects);

        std::unordered_set<std::string> foundCertificateSubjects;
        EXPECT_EQ(expectedCertificates.size(), objectsCount);
        for (int ind = 0; ind < objectsCount; ind++) {
            X509_OBJECT *object = sk_X509_OBJECT_value(objects, ind);
            ASSERT_NE(nullptr, object);

            if (X509_LU_X509 == X509_OBJECT_get_type(object))
            {
                X509* objectCertificate = X509_OBJECT_get0_X509(object);
                ASSERT_NE(nullptr, objectCertificate);
                X509_name_st* subjectName = X509_get_subject_name(objectCertificate);
                ASSERT_NE(nullptr, subjectName);

                std::string subjectString = x509NametoString(subjectName);

                TVLOG(1) << "trusted store certificate: " << subjectString;
                foundCertificateSubjects.emplace(subjectString);

                EXPECT_NE(expectedCertificates.end(), expectedCertificates.find(subjectString))
                                << "unexpected certificate in TSL: [" << subjectString << "]";
            }
        }

        for (const std::string& certificate : expectedCertificates)
        {
            EXPECT_NE(foundCertificateSubjects.end(), foundCertificateSubjects.find(certificate))
                            << "missing certificate in TSL: [" << certificate << "]";
        }
    }

    void validateBnaStore(X509Store& store) //NOLINT(readability-function-cognitive-complexity)
    {
        ASSERT_NE(nullptr, store.getStore());

        STACK_OF(X509_OBJECT) *objects =
            X509_STORE_get0_objects(store.getStore());
        ASSERT_NE(nullptr, objects);

        int objectsCount = sk_X509_OBJECT_num(objects);
        size_t certificatesCount = 0;

        for (int ind = 0; ind < objectsCount; ind++) {
            X509_OBJECT *object = sk_X509_OBJECT_value(objects, ind);
            ASSERT_NE(nullptr, object);

            if (X509_LU_X509 == X509_OBJECT_get_type(object))
            {
                X509* objectCertificate = X509_OBJECT_get0_X509(object);
                ASSERT_NE(nullptr, objectCertificate);
                X509_name_st* subjectName = X509_get_subject_name(objectCertificate);
                ASSERT_NE(nullptr, subjectName);

                TVLOG(1) << "trusted store certificate: " << x509NametoString(subjectName);;
                certificatesCount++;
            }
        }

        // the long life test BNetzA-VL contains more certificates,
        // but there are withdrawn certificates
        // and the test version contains some duplicate certificates,
        // so there are only 206 unique not withdrawn certificates
        ASSERT_EQ(206, certificatesCount);
    }

    static std::string sha256HexRN(const std::string& input)
    {
        return String::toHexString(Hash::sha256(input)) + "\r\n";
    }

    Certificate getCACert(std::string_view id)
    {
        using namespace std::string_literals;
        return Certificate::fromPem(
            resourceManager.getStringResource("test/generated_pki/"s.append(id).append("/ca.pem")));
    }

    Certificate getCert(std::string_view issuerId, std::string_view id)
    {
        std::filesystem::path pkiPath{"test/generated_pki", std::filesystem::path::generic_format};
        return Certificate::fromPem(resourceManager.getStringResource(
            (pkiPath / issuerId / "certificates" / id / id).replace_extension("pem").native()));
    }

    ResourceManager& resourceManager = ResourceManager::instance();

    static constexpr char ocspUrl[] = "http://ocsp.test.ibm.de/";

    static constexpr char sub_ca1_ec[] = "sub_ca1_ec";
    static constexpr char outdated_ca_ec[] = "outdated_ca_ec";
    static constexpr char qes_cert1_ec[] = "qes_cert1_ec";
    static constexpr char qes_cert2_ec[] = "qes_cert2_ec";
};


TEST_F(TslManagerTest, validTsl_Success)
{
    const std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>();

    X509Store store = manager->getTslTrustedCertificateStore(TslMode::TSL, std::nullopt);
    ASSERT_NO_FATAL_FAILURE(validateTslStore(store));

    X509Store bnaStore = manager->getTslTrustedCertificateStore(TslMode::BNA, std::nullopt);
    ASSERT_NO_FATAL_FAILURE(validateBnaStore(bnaStore));
}


TEST_F(TslManagerTest, outdatedTslUpdate_Success)
{
    bool hookIsCalled = false;
    const std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        nullptr,
        {[&hookIsCalled](void) mutable -> void {hookIsCalled = true;}},
        {},
        std::nullopt,
        TslTestHelper::createOutdatedTslTrustStore());

    // the new tsl must be imported
    X509Store store = manager->getTslTrustedCertificateStore(TslMode::TSL, std::nullopt);
    ASSERT_NO_FATAL_FAILURE(validateTslStore(store));

    X509Store bnaStore = manager->getTslTrustedCertificateStore(TslMode::BNA, std::nullopt);
    ASSERT_NO_FATAL_FAILURE(validateBnaStore(bnaStore));

    EXPECT_TRUE(hookIsCalled);
}


TEST_F(TslManagerTest, outdatedTslUpdateGetsOutdated_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    const std::string newTslContent =
        ResourceManager::instance().getStringResource("test/generated_pki/tsl/TSL_outdated.xml");

    const std::string tslDownloadUrl = "https://download-ref.tsl.telematik-test:443/ECC/ECC-RSA_TSL-ref.xml";
    std::shared_ptr<UrlRequestSenderMock> requestSender = std::make_shared<UrlRequestSenderMock>(
        std::unordered_map<std::string, std::string>{
            {"https://download-ref.tsl.telematik-test:443/ECC/ECC-RSA_TSL-ref.sha2", sha256HexRN(newTslContent)},
            {"http://download-ref.tsl.telematik-test:80/ECC/ECC-RSA_TSL-ref.xml", newTslContent},
            {tslDownloadUrl, newTslContent}});

    auto mgr = TslTestHelper::createTslManager<TslManager>(
                               requestSender,
                               {},
                               {},
                               std::nullopt,
                               TslTestHelper::createOutdatedTslTrustStore(tslDownloadUrl));

    EXPECT_TSL_ERROR_THROW(mgr->updateTrustStoresOnDemand(),
                           {TslErrorCode::VALIDITY_WARNING_2},
                           HttpStatus::InternalServerError);
}


TEST_F(TslManagerTest, validTslOutdatedBna_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    EnvironmentVariableGuard guard("ERP_TSL_INITIAL_CA_DER_PATH", ResourceManager::getAbsoluteFilename("test/generated_pki/sub_ca1_ec/ca.der"));

    const std::string tslContent =
        ResourceManager::instance().getStringResource("test/generated_pki/tsl/TSL_valid.xml");

    const std::string bnaContent =
        ResourceManager::instance().getStringResource("test/generated_pki/tsl/TSL_outdated.xml");
    std::shared_ptr<UrlRequestSenderMock> requestSender = std::make_shared<UrlRequestSenderMock>(
        std::unordered_map<std::string, std::string>{
            {"http://download-ref.tsl.telematik-test:80/ECC/ECC-RSA_TSL-ref.xml", tslContent},
            {"https://download-ref.tsl.telematik-test:443/ECC/ECC-RSA_TSL-ref.sha2", sha256HexRN(tslContent)},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.xml", bnaContent},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.sha2", sha256HexRN(bnaContent)}});

    const std::vector<TslErrorCode> errorCodes{TslErrorCode::VL_UPDATE_ERROR, TslErrorCode::TSL_SCHEMA_NOT_VALID};
    auto mgr = TslTestHelper::createTslManager<TslManager>(requestSender);

    EXPECT_TSL_ERROR_THROW(mgr->updateTrustStoresOnDemand(),
                           errorCodes,
                           HttpStatus::InternalServerError);
}


TEST_F(TslManagerTest, validTslNoHttpSha2_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    const std::string newTslContent =
        ResourceManager::instance().getStringResource("test/generated_pki/tsl/TSL_outdated.xml");

    const std::string tslDownloadUrl = "https://download-ref.tsl.telematik-test:443/ECC/ECC-RSA_TSL-ref.xml";
    std::shared_ptr<UrlRequestSenderMock> requestSender =
        std::make_shared<UrlRequestSenderMock>(std::unordered_map<std::string, std::string>{
            {"http://download-ref.tsl.telematik-test:80/ECC/ECC-RSA_TSL-ref.xml", newTslContent},
            {tslDownloadUrl, newTslContent}});
    // only an outdated trust store will try to download the sha2 file
    auto mgr = TslTestHelper::createTslManager<TslManager>(requestSender, {}, {}, std::nullopt,
                                                           TslTestHelper::createOutdatedTslTrustStore(tslDownloadUrl));

    // fail if no sha2 per https is available
    const std::vector<TslErrorCode> errorCodes{TslErrorCode::VALIDITY_WARNING_2, TslErrorCode::TSL_DOWNLOAD_ERROR};
    EXPECT_TSL_ERROR_THROW(mgr->updateTrustStoresOnDemand(), errorCodes, HttpStatus::InternalServerError);
}


TEST_F(TslManagerTest, loadTslWithInvalidTslSignerCertificate_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    auto& resourceManager = ResourceManager::instance();
    const std::string tslContent = resourceManager.getStringResource("test/generated_pki/tsl/TSL_wrongSigner.xml");
    const std::string bnaContent = resourceManager.getStringResource("test/generated_pki/tsl/BNA_EC_valid.xml");
    std::shared_ptr<UrlRequestSenderMock> requestSender = std::make_shared<UrlRequestSenderMock>(
        std::unordered_map<std::string, std::string>{
            {"http://download-ref.tsl.telematik-test:80/ECC/ECC-RSA_TSL-ref.xml", tslContent},
            {"https://download-ref.tsl.telematik-test:443/ECC/ECC-RSA_TSL-ref.sha2", sha256HexRN(tslContent)},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.xml", bnaContent},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.sha2", sha256HexRN(bnaContent)}});

    const std::vector<TslErrorCode> errorCodes{TslErrorCode::TSL_INIT_ERROR, TslErrorCode::WRONG_EXTENDEDKEYUSAGE};
    auto mgr = TslTestHelper::createTslManager<TslManager>(requestSender);

    EXPECT_TSL_ERROR_THROW(mgr->updateTrustStoresOnDemand(),
                           errorCodes,
                           HttpStatus::InternalServerError);

}


TEST_F(TslManagerTest, validateQesCertificate_Success)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    const Certificate certificateCA = getCACert(sub_ca1_ec);

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {ocspUrl,
             {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

    ASSERT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()));
}


TEST_F(TslManagerTest, validateQesCertificate_OutdatedCAButValid_Success)
{
    const Certificate certificate = getCert(outdated_ca_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    const Certificate certificateCA = getCACert(outdated_ca_ec);

    const std::string tslContent =
        ResourceManager::instance().getStringResource("test/generated_pki/tsl/TSL_valid.xml");
    const std::string bnaContent = ResourceManager::instance().getStringResource("test/generated_pki/tsl/BNA_EC_outdated_ca.xml");
    std::shared_ptr<UrlRequestSenderMock> requestSender = std::make_shared<UrlRequestSenderMock>(
        std::unordered_map<std::string, std::string>{
            {"http://download-ref.tsl.telematik-test:80/ECC/ECC-RSA_TSL-ref.xml", tslContent},
            {"https://download-ref.tsl.telematik-test:443/ECC/ECC-RSA_TSL-ref.sha2", sha256HexRN(tslContent)},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.xml", bnaContent},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.sha2", sha256HexRN(bnaContent)}});

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        requestSender,
        {},
        {
            {ocspUrl,
             {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

    ASSERT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()));
}


TEST_F(TslManagerTest, validateQesCertificate_OutdatedCAInvalid_Failure)
{
    const Certificate certificate = getCert(outdated_ca_ec, qes_cert2_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    const Certificate certificateCA = getCACert(outdated_ca_ec);

    const std::string tslContent =
        ResourceManager::instance().getStringResource("test/generated_pki/tsl/TSL_valid.xml");
    const std::string bnaContent = ResourceManager::instance().getStringResource("test/generated_pki/tsl/BNA_EC_outdated_ca.xml");
    std::shared_ptr<UrlRequestSenderMock> requestSender = std::make_shared<UrlRequestSenderMock>(
        std::unordered_map<std::string, std::string>{
            {"http://download-ref.tsl.telematik-test:80/ECC/ECC-RSA_TSL-ref.xml", tslContent},
            {"https://download-ref.tsl.telematik-test:443/ECC/ECC-RSA_TSL-ref.sha2", sha256HexRN(tslContent)},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.xml", bnaContent},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.sha2", sha256HexRN(bnaContent)}});

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        requestSender,
        {},
        {
            {ocspUrl,
             {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::CERTIFICATE_NOT_VALID_MATH},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, validateQesCertificate_UnexpectedCA_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    const std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>();

    const std::string certificatePem =
        FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/QES-CertificateWithUnexpectedCA.pem");
    const Certificate certificate = Certificate::fromPem(certificatePem);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::CA_CERT_MISSING},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, validateQesCertificate_UnexpectedCriticalExtension_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    const std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>();

    const std::string certificatePem =
        FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/QES-CertificateWithUnexpectedCritical.pem");
    const Certificate certificate = Certificate::fromPem(certificatePem);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::CERT_TYPE_MISMATCH},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, oudatedInitialTslNoUpdate_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    std::shared_ptr<UrlRequestSenderMock> requestSender = std::make_shared<UrlRequestSenderMock>(
        std::unordered_map<std::string, std::string>{});

    const std::vector<TslErrorCode> errorCodes{TslErrorCode::VALIDITY_WARNING_2, TslErrorCode::TSL_DOWNLOAD_ERROR};
    auto mgr = TslTestHelper::createTslManager<TslManager>(
                                requestSender,
                                {},
                                {},
                                std::nullopt,
                                TslTestHelper::createOutdatedTslTrustStore());

    EXPECT_TSL_ERROR_THROW(mgr->updateTrustStoresOnDemand(),
                           errorCodes,
                           HttpStatus::InternalServerError);
}

struct TslManagerOcspTestParam
{
    std::string name;
    MockOcsp::CertificateOcspTestMode mockOcspMode;
    TslErrorCode expectedErrorCode;
};


class TslManagerOcspTest : public TslManagerTest, public testing::WithParamInterface<TslManagerOcspTestParam> {

};

TEST_P(TslManagerOcspTest, validateQesCertificateOcsp)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = getCACert(sub_ca1_ec);

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {ocspUrl,
             {{certificate, certificateCA, GetParam().mockOcspMode}}}});

    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {GetParam().expectedErrorCode},
                           HttpStatus::BadRequest);
}


// clang-format off
INSTANTIATE_TEST_SUITE_P(Fail, TslManagerOcspTest, testing::ValuesIn<std::list<TslManagerOcspTestParam>>({
    {"Revoked", MockOcsp::CertificateOcspTestMode::REVOKED, TslErrorCode::CERT_REVOKED},
    {"CertHashMissing", MockOcsp::CertificateOcspTestMode::CERTHASH_MISSING, TslErrorCode::CERTHASH_EXTENSION_MISSING},
    {"CertHashMismatch", MockOcsp::CertificateOcspTestMode::CERTHASH_MISMATCH, TslErrorCode::CERTHASH_MISMATCH},
    {"WrongCertId", MockOcsp::CertificateOcspTestMode::WRONG_CERTID, TslErrorCode::OCSP_CHECK_REVOCATION_ERROR},
    {"WrongProducedAt", MockOcsp::CertificateOcspTestMode::WRONG_PRODUCED_AT, TslErrorCode::PROVIDED_OCSP_RESPONSE_NOT_VALID},
    {"WrongThisUpdate", MockOcsp::CertificateOcspTestMode::WRONG_THIS_UPDATE, TslErrorCode::PROVIDED_OCSP_RESPONSE_NOT_VALID}

}), [](const auto& info){ return info.param.name; });

// clang-format on


TEST_F(TslManagerTest, validateQesCertificateOcspUnknown_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = getCACert(sub_ca1_ec);

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {ocspUrl,
             {}}});

    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::CERT_UNKNOWN},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, DISABLED_validateQesCertificateOcspNotAvailable_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    const std::string certificatePem =
        FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/80276883110000129084-C_HP_QES_E256.pem");
    const Certificate certificate = Certificate::fromPem(certificatePem);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = Certificate::fromBase64Der(FileHelper::readFileAsString(
        std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/80276883110000129084-Issuer.base64.der"));

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>();

    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES},
                                                      TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::OCSP_NOT_AVAILABLE}, HttpStatus::BackendCallFailed);
}


TEST_F(TslManagerTest, validateQesCertificateOcspCertificateUnknown_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = getCACert(sub_ca1_ec);

    // the response is signed by the default OCSP responder, which is neither a delegated responder of a CA
    // nor part of the BNetzA-VL, as it is removed from the trust store below
    const MockOcsp::CertificatePair certificatePair{
        .certificate = certificate,
        .issuer = certificateCA,
        .testMode = MockOcsp::CertificateOcspTestMode::SUCCESS,
        .responderCertificate = TslTestHelper::getDefaultOcspCertificate(),
        .responderPrivateKey = TslTestHelper::getDefaultOcspPrivateKey()};
    std::shared_ptr<TslManager> manager =
        TslTestHelper::createTslManager<TslManager>({}, {}, {{ocspUrl, {certificatePair}}});

    std::weak_ptr<TslManager> mgrWeakPtr{manager};
    manager->addPostUpdateHook([mgrWeakPtr] {
        auto tslManager = mgrWeakPtr.lock();
        if (! tslManager)
            return;
        TslTestHelper::removeCertificateFromTrustStore(TslTestHelper::getDefaultOcspCertificate(), *tslManager,
                                                       TslMode::BNA);
        TslTestHelper::removeCertificateFromTrustStore(TslTestHelper::getDefaultOcspCertificateCa(), *tslManager,
                                                       TslMode::BNA);
    });

    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::OCSP_CERT_MISSING},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, DISABLED_validateQesCertificateOcspCertificateSignedByBnaCa_Success)
{
    const std::string certificatePem =
        FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/80276883110000129084-C_HP_QES_E256.pem");
    const Certificate certificate = Certificate::fromPem(certificatePem);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = Certificate::fromBase64Der(FileHelper::readFileAsString(
        std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/80276883110000129084-Issuer.base64.der"));

    const Certificate wansimOcspSigner =
        Certificate::fromPem(FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/OcspWansimCertificate.pem"));
    const Certificate wansimOcspSignerCA =
        Certificate::fromBase64Der(FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/OcspWansimCertificateCA.base64.der"));

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {"http://ehca-testref.komp-ca.telematik-test:8080/status/qocsp",
                {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}},
        wansimOcspSigner);

    std::weak_ptr<TslManager> mgrWeakPtr{manager};
    manager->addPostUpdateHook([mgrWeakPtr, wansimOcspSignerCA] {
        auto tslManager = mgrWeakPtr.lock();
        if (! tslManager)
            return;
        TslTestHelper::addCaCertificateToTrustStore(wansimOcspSignerCA, *tslManager, TslMode::BNA);
    });

    EXPECT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()));
}


TEST_F(TslManagerTest, validateQesCertificateNoHistoryIgnoreTimestamp_Success)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = getCACert(sub_ca1_ec);

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {ocspUrl,
                {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});
    // set CA StatusStartingTime to the "valid from" timestamp of the certificate
    auto certificateValidFromTm = x509Certificate.getNotBefore();
    const auto certificateValidFrom = std::chrono::system_clock::from_time_t(timegm(&certificateValidFromTm));
    std::weak_ptr<TslManager> mgrWeakPtr{manager};

    manager->addPostUpdateHook([mgrWeakPtr, certificateValidFrom, certificateCA] {
        auto tslManager = mgrWeakPtr.lock();
        if (! tslManager)
            return;
        TslTestHelper::setCaCertificateTimestamp(certificateValidFrom, certificateCA, *tslManager, TslMode::BNA);
    });

    ASSERT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()));
}


TEST_F(TslManagerTest, validateQesCertificateOcspCached_Success)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = getCACert(sub_ca1_ec);

    const std::string tslContent = resourceManager.getStringResource("test/generated_pki/tsl/TSL_valid.xml");
    const std::string bnaContent = resourceManager.getStringResource("test/generated_pki/tsl/BNA_EC_valid.xml");
    std::shared_ptr<UrlRequestSenderMock> requestSender = std::make_shared<UrlRequestSenderMock>(
        std::unordered_map<std::string, std::string>{
            {"http://download-ref.tsl.telematik-test:80/ECC/ECC-RSA_TSL-ref.xml", tslContent},
            {"https://download-ref.tsl.telematik-test:443/ECC/ECC-RSA_TSL-ref.sha2", sha256HexRN(tslContent)},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.xml", bnaContent},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.sha2", sha256HexRN(bnaContent)}});

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        requestSender,
        {},
        {
            {ocspUrl,
                {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

    ASSERT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()));

    // turn OCSP-Responder off, the cached answer must be used
    requestSender->setUrlHandler(ocspUrl,
                                 [](const std::string&) -> ClientResponse
                                 {
                                     Header header;
                                     header.setStatus(HttpStatus::NotFound);
                                     header.setContentLength(0);
                                     return ClientResponse(header, "");
                                 });

    ASSERT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()));
}


TEST_F(TslManagerTest, validateQesCertificateNoTslUpdate_Success)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = getCACert(sub_ca1_ec);

    const std::string tslContent = resourceManager.getStringResource("test/generated_pki/tsl/TSL_valid.xml");
    const std::string bnaContent = resourceManager.getStringResource("test/generated_pki/tsl/BNA_EC_valid.xml");
    const std::string tslSha2Url = "https://download-ref.tsl.telematik-test:443/ECC/ECC-RSA_TSL-ref.sha2";
    std::shared_ptr<UrlRequestSenderMock> requestSender = std::make_shared<UrlRequestSenderMock>(
        std::unordered_map<std::string, std::string>{
            {"http://download-ref.tsl.telematik-test:80/ECC/ECC-RSA_TSL-ref.xml", tslContent},
            {tslSha2Url, sha256HexRN(tslContent)},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.xml", bnaContent},
            {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.sha2", sha256HexRN(bnaContent)}});

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        requestSender,
        {},
        {
            {ocspUrl,
                {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

    ASSERT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()));

    // no update should happen at this point, throw exception if it happens
    requestSender->setUrlHandler(tslSha2Url,
                                 [](const std::string&) -> ClientResponse
                                 {
                                     // logic_error is not expected and is transported
                                     throw std::logic_error("error");
                                 });

    ASSERT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, TslTestHelper::getDefaultTestOcspCheckDescriptor()));
}


TEST_F(TslManagerTest, validateIdpCertificateWrongType_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    X509Certificate x509Certificate =
        X509Certificate::createFromBase64(
            FileHelper::readFileAsString(
                std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-WrongType.base64.der"));

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>();

    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(TslMode::TSL, x509Certificate, {CertificateType::C_FD_SIG}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::CERT_TYPE_MISMATCH},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, validateIdpCertificateExpired_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    Certificate idpCertificate =
        Certificate::fromPem(
                FileHelper::readFileAsString(
                    std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-Expired.pem"));

    Certificate idpCertificateCa = Certificate::fromPem(
        FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-Wansim-CA.pem"));

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {"http://ocsp-testref.tsl.telematik-test/ocsp",
                {{TslTestHelper::getTslSignerCertificate(), TslTestHelper::getTslSignerCACertificate(), MockOcsp::CertificateOcspTestMode::SUCCESS},
                    {idpCertificate, idpCertificateCa, MockOcsp::CertificateOcspTestMode::SUCCESS}}}}
    );

    TslTestHelper::addCaCertificateToTrustStore(
        idpCertificateCa,
        *manager,
        TslMode::TSL);

    X509Certificate x509Idp = X509Certificate::createFromBase64(idpCertificate.toBase64Der());
    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(
                               TslMode::TSL,
                               x509Idp,
                               {CertificateType::C_FD_SIG},
                               TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::CERTIFICATE_NOT_VALID_TIME},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, validateIdpCertificateMissingPolicy_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    Certificate idpCertificate =
        Certificate::fromPem(
            FileHelper::readFileAsString(
                std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-MissingPolicy.pem"));

    Certificate idpCertificateCa = Certificate::fromPem(
        FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-Wansim-CA.pem"));

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {"http://ocsp-testref.tsl.telematik-test/ocsp",
                {{TslTestHelper::getTslSignerCertificate(), TslTestHelper::getTslSignerCACertificate(), MockOcsp::CertificateOcspTestMode::SUCCESS},
                    {idpCertificate, idpCertificateCa, MockOcsp::CertificateOcspTestMode::SUCCESS}}}}
    );

    TslTestHelper::addCaCertificateToTrustStore(
        idpCertificateCa,
        *manager,
        TslMode::TSL);

    X509Certificate x509Idp = X509Certificate::createFromBase64(idpCertificate.toBase64Der());
    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(
                                TslMode::TSL,
                                x509Idp,
                                {CertificateType::C_FD_SIG}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::CERT_TYPE_INFO_MISSING},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, validateIdpCertificateUnknownCaKnownDn_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    Certificate idpCertificate =
        Certificate::fromPem(
            FileHelper::readFileAsString(
                std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-Wansim.pem"));

    Certificate idpCertificateCa = Certificate::fromPem(
        FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-Wansim-CA.pem"));

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {"http://ocsp-testref.tsl.telematik-test/ocsp",
                {{TslTestHelper::getTslSignerCertificate(), TslTestHelper::getTslSignerCACertificate(), MockOcsp::CertificateOcspTestMode::SUCCESS},
                    {idpCertificate, idpCertificateCa, MockOcsp::CertificateOcspTestMode::SUCCESS}}}}
    );

    // the CA is inserted into trust store with different subject key identifier
    std::weak_ptr<TslManager> mgrWeakPtr{manager};

    manager->addPostUpdateHook([mgrWeakPtr, idpCertificateCa] {
        auto tslManager = mgrWeakPtr.lock();
        if (! tslManager)
            return;
        TslTestHelper::addCaCertificateToTrustStore(
            idpCertificateCa,
            *tslManager,
            TslMode::TSL,
            "differentSubjectKeyIdentifier");
    });

    X509Certificate x509Idp = X509Certificate::createFromBase64(idpCertificate.toBase64Der());
    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(
                                TslMode::TSL,
                                x509Idp,
                                {CertificateType::C_FD_SIG}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::AUTHORITYKEYID_DIFFERENT},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, validateIdpCertificateCAUnsupportedType_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    Certificate idpCertificate =
        Certificate::fromPem(
            FileHelper::readFileAsString(
                std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-Wansim.pem"));

    Certificate idpCertificateCa = Certificate::fromPem(
        FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-Wansim-CA.pem"));

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {"http://ocsp-testref.tsl.telematik-test/ocsp",
                {{TslTestHelper::getTslSignerCertificate(), TslTestHelper::getTslSignerCACertificate(), MockOcsp::CertificateOcspTestMode::SUCCESS},
                    {idpCertificate, idpCertificateCa, MockOcsp::CertificateOcspTestMode::SUCCESS}}}}
    );

    // the CA is inserted into trust store with different supported certificate type id
    std::weak_ptr<TslManager> mgrWeakPtr{manager};

    manager->addPostUpdateHook([mgrWeakPtr, idpCertificateCa] {
        auto tslManager = mgrWeakPtr.lock();
        if (! tslManager)
            return;
        TslTestHelper::addCaCertificateToTrustStore(
            idpCertificateCa,
            *tslManager,
            TslMode::TSL,
            std::nullopt,
            TslService::oid_egk_aut);
    });

    X509Certificate x509Idp = X509Certificate::createFromBase64(idpCertificate.toBase64Der());
    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(
                                TslMode::TSL,
                                x509Idp,
                                {CertificateType::C_FD_SIG}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::CERT_TYPE_CA_NOT_AUTHORIZED},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, validateIdpCertificateCaNotAuthorized_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    Certificate idpCertificate =
        Certificate::fromPem(
            FileHelper::readFileAsString(
                std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-Wansim.pem"));

    Certificate idpCertificateCa = Certificate::fromPem(
        FileHelper::readFileAsString(
            std::string{TEST_DATA_DIR} + "/tsl/X509Certificate/IDP-Wansim-CA.pem"));

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {},
        {},
        {
            {"http://ocsp-testref.tsl.telematik-test/ocsp",
                {{TslTestHelper::getTslSignerCertificate(), TslTestHelper::getTslSignerCACertificate(), MockOcsp::CertificateOcspTestMode::SUCCESS},
                    {idpCertificate, idpCertificateCa, MockOcsp::CertificateOcspTestMode::SUCCESS}}}}
    );

    // the CA is inserted into trust store with different subject key identifier
    std::weak_ptr<TslManager> mgrWeakPtr{manager};

    manager->addPostUpdateHook([mgrWeakPtr, idpCertificateCa] {
        auto tslManager = mgrWeakPtr.lock();
        if (! tslManager)
            return;
        TslTestHelper::addCaCertificateToTrustStore(idpCertificateCa, *tslManager, TslMode::TSL,
                                                    "differentSubjectKeyIdentifier");
    });

    X509Certificate x509Idp = X509Certificate::createFromBase64(idpCertificate.toBase64Der());
    EXPECT_TSL_ERROR_THROW(manager->verifyCertificate(
                                TslMode::TSL,
                                x509Idp,
                                {CertificateType::C_FD_SIG}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                           {TslErrorCode::AUTHORITYKEYID_DIFFERENT},
                           HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, revokedOcspResponseStatus_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    auto cert = Certificate::fromPem(CFdSigErpTestHelper::cFdSigErp());
    X509Certificate certX509 = X509Certificate::createFromBase64(cert.toBase64Der());
    auto certCA = Certificate::fromPem(CFdSigErpTestHelper::cFdSigErpSigner());
    auto privKey = EllipticCurveUtils::pemToPrivatePublicKeyPair(SafeString{CFdSigErpTestHelper::cFdSigErpPrivateKey()});
    const std::string ocspUrl(CFdSigErpTestHelper::cFsSigErpOcspUrl());

    // trigger revoked status in OCSP-Responder for the certificate
    std::shared_ptr<TslManager> tslManager = TslTestHelper::createTslManager<TslManager>(
        {}, {}, {{ocspUrl, {{cert, certCA, MockOcsp::CertificateOcspTestMode::REVOKED}}}});

    EXPECT_TSL_ERROR_THROW(
        tslManager->getCertificateOcspResponse(TslMode::TSL, certX509, {CertificateType::C_FD_OSIG}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
        {TslErrorCode::CERT_REVOKED},
        HttpStatus::BadRequest);

    // the second call is done to test handling of the OCSP-Response from cache
    EXPECT_TSL_ERROR_THROW(
        tslManager->getCertificateOcspResponse(TslMode::TSL, certX509, {CertificateType::C_FD_OSIG}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
        {TslErrorCode::CERT_REVOKED},
        HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, unknownOcspResponseStatus_Fail)//NOLINT(readability-function-cognitive-complexity)
{
    auto cert = Certificate::fromPem(CFdSigErpTestHelper::cFdSigErp());
    X509Certificate certX509 = X509Certificate::createFromBase64(cert.toBase64Der());
    auto certCA = Certificate::fromPem(CFdSigErpTestHelper::cFdSigErpSigner());
    auto privKey = EllipticCurveUtils::pemToPrivatePublicKeyPair(SafeString{CFdSigErpTestHelper::cFdSigErpPrivateKey()});
    const std::string ocspUrl(CFdSigErpTestHelper::cFsSigErpOcspUrl());

    // trigger unknown status in OCSP-Responder for the certificate
    std::shared_ptr<TslManager> tslManager = TslTestHelper::createTslManager<TslManager>(
        {}, {}, {{ocspUrl, {}}});

    EXPECT_TSL_ERROR_THROW(
        tslManager->getCertificateOcspResponse(TslMode::TSL, certX509, {CertificateType::C_FD_OSIG}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
        {TslErrorCode::CERT_UNKNOWN},
        HttpStatus::BadRequest);

    // the second call is done to test handling of the OCSP-Response from cache
    EXPECT_TSL_ERROR_THROW(
        tslManager->getCertificateOcspResponse(TslMode::TSL, certX509, {CertificateType::C_FD_OSIG}, TslTestHelper::getDefaultTestOcspCheckDescriptor()),
        {TslErrorCode::CERT_UNKNOWN},
        HttpStatus::BadRequest);
}


TEST_F(TslManagerTest, fromCacheFlag)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = getCACert(sub_ca1_ec);

    const std::string tslContent = resourceManager.getStringResource("test/generated_pki/tsl/TSL_valid.xml");
    const std::string bnaContent = resourceManager.getStringResource("test/generated_pki/tsl/BNA_EC_valid.xml");

    auto requestSender = std::make_shared<UrlRequestSenderMock>(std::unordered_map<std::string, std::string>{
        {TslTestHelper::shaDownloadUrl, sha256HexRN(tslContent)},
        {TslTestHelper::tslDownloadUrl, tslContent},
        {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.xml", bnaContent},
        {"https://download-testref.bnetzavl.telematik-test:443/BNA-TSL.sha2", sha256HexRN(bnaContent)},
    });
    TslTestHelper::setOcspUslRequestHandlerTslSigner(*requestSender);

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        requestSender, {}, {{ocspUrl, {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

    {
        auto responseData = manager->getCertificateOcspResponse(
            TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES},
            {OcspCheckDescriptor::OcspCheckMode::FORCE_OCSP_REQUEST_ALLOW_CACHE,
            {std::nullopt, std::chrono::seconds{842000}},
            {}});

        EXPECT_FALSE(responseData.fromCache);
    }
    // force a new OCSP request and simulate a network error
    requestSender->setUrlHandler(ocspUrl, [](const std::string&) -> ClientResponse {
        Header header;
        header.setStatus(HttpStatus::NetworkConnectTimeoutError);
        header.setContentLength(0);
        return {header, ""};
    });
    {
        auto responseData = manager->getCertificateOcspResponse(
            TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES},
            {OcspCheckDescriptor::OcspCheckMode::FORCE_OCSP_REQUEST_ALLOW_CACHE,
            {std::nullopt, std::chrono::seconds{842000}},
            {}});

        EXPECT_TRUE(responseData.fromCache);
    }
}


TEST_F(TslManagerTest, permitOutdatedProducedAt)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    const Certificate certificateCA = getCACert(sub_ca1_ec);
    OcspCertidPtr certId(OCSP_cert_to_id(nullptr, certificate.toX509(), certificateCA.toX509()));

    const auto certPairValid = MockOcsp::CertificatePair{
        .certificate = certificate,
        .issuer = certificateCA,
        .testMode = MockOcsp::CertificateOcspTestMode::SUCCESS
    };

    auto ocspCert = TslTestHelper::getDefaultOcspCertificate();
    auto ocspKey = TslTestHelper::getDefaultOcspPrivateKey();
    auto outdatedResponse = MockOcsp::createWithDelegatedResponder(certId.get(), {certPairValid}, ocspCert, ocspKey).toDer();
    // as we cannot modify producedAt value in the ocsp response other than by modifying the system time,
    // wait a few seconds, so by moving the reference time forward, outdatedResponse will be seen as outdated
    // while the ocsp response from the manager is within the 37 seconds of tolerance
    std::this_thread::sleep_for(std::chrono::seconds{3});

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>({}, {}, {{ocspUrl, {certPairValid}}});

    auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
    checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_OR_CACHE_REQUEST_IF_OUTDATED;

// GEMREQ-start A_24913

    using enum MockOcsp::CertificateOcspTestMode;
    // in this PROVIDED_OR_CACHE_REQUEST_IF_OUTDATED mode, an outdated ocsp response is allowed
    // and falling back to the cache/ocsp request
    {
        checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(outdatedResponse);
        ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);
        checkDescriptor.timeSettings.referenceTimePoint = std::chrono::system_clock::now() + std::chrono::seconds{35};
        checkDescriptor.timeSettings.gracePeriod = std::chrono::seconds{0};

        ASSERT_NO_THROW(
            manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor));
    }

    // fail on any other error
    for (auto testMode : {REVOKED, CERTHASH_MISMATCH, CERTHASH_MISSING, WRONG_CERTID, WRONG_THIS_UPDATE})
    {
        auto certPairInvalid = certPairValid;
        certPairInvalid.testMode = testMode;
        auto response =
            MockOcsp::createWithDelegatedResponder(certId.get(), {certPairInvalid}, ocspCert, ocspKey).toDer();
        checkDescriptor.timeSettings.referenceTimePoint = std::chrono::system_clock::now();
        checkDescriptor.timeSettings.gracePeriod = std::chrono::seconds{600};
        checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(response);
        EXPECT_THROW(
            manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor),
            TslError);
    }
// GEMREQ-end A_24913
}


namespace
{
    /**
     * Creates a certificate that merely *claims* to be issued by `ca`: issuer DN and AuthorityKeyIdentifier are
     * copied from the CA (both are public fields), but the certificate is signed with the attacker's own key,
     * the CA never signed it.
     */
    Certificate createForgedOcspSignerClaimingIssuer(const Certificate& ca, shared_EVP_PKEY& attackerKey)
    {
        Certificate caCopy = ca;
        shared_X509 caX509 = caCopy.toX509();

        shared_X509 forged = shared_X509::make(X509_new());
        OpenSslExpect(forged != nullptr, "can not create X509");
        X509_set_version(forged.get(), 2);
        ASN1_INTEGER_set(X509_get_serialNumber(forged.get()), 0x4242);
        X509_gmtime_adj(X509_getm_notBefore(forged.get()), -3600);
        X509_gmtime_adj(X509_getm_notAfter(forged.get()), 24L * 3600L);
        OpenSslExpect(X509_set_pubkey(forged.get(), attackerKey.get()) == 1, "can not set public key");

        X509_NAME* subject = X509_get_subject_name(forged.get());
        X509_NAME_add_entry_by_txt(subject, "C", MBSTRING_ASC, reinterpret_cast<const unsigned char*>("DE"), -1, -1, 0);
        X509_NAME_add_entry_by_txt(subject, "CN", MBSTRING_ASC,
                                   reinterpret_cast<const unsigned char*>("Forged OCSP Signer"), -1, -1, 0);
        // copy the issuer DN of the real CA
        OpenSslExpect(X509_set_issuer_name(forged.get(), X509_get_subject_name(caX509.get())) == 1,
                      "can not set issuer name");

        X509V3_CTX ctx;
        X509V3_set_ctx(&ctx, caX509.get(), forged.get(), nullptr, nullptr, 0);
        // copy the AuthorityKeyIdentifier of the real CA (taken from the CA's SubjectKeyIdentifier)
        std::unique_ptr<X509_EXTENSION, decltype(&X509_EXTENSION_free)> aki(
            X509V3_EXT_conf_nid(nullptr, &ctx, NID_authority_key_identifier, "keyid:always"), X509_EXTENSION_free);
        OpenSslExpect(aki != nullptr, "can not create AKI extension");
        OpenSslExpect(X509_add_ext(forged.get(), aki.get(), -1) == 1, "can not add AKI extension");
        std::unique_ptr<X509_EXTENSION, decltype(&X509_EXTENSION_free)> eku(
            X509V3_EXT_conf_nid(nullptr, &ctx, NID_ext_key_usage, "OCSPSigning"), X509_EXTENSION_free);
        OpenSslExpect(eku != nullptr, "can not create EKU extension");
        OpenSslExpect(X509_add_ext(forged.get(), eku.get(), -1) == 1, "can not add EKU extension");

        // signed with the attacker's key, NOT with the CA's key
        OpenSslExpect(X509_sign(forged.get(), attackerKey.get(), EVP_sha256()) > 0, "can not sign forged certificate");
        return Certificate(std::move(forged));
    }

    /// Creates an OCSP response that claims `certificate` is `good`, signed by a forged signer certificate.
    std::string createForgedGoodOcspResponse(const Certificate& certificate, const Certificate& certificateCA)
    {
        auto attackerKey = shared_EVP_PKEY::make(EVP_EC_gen("P-256"));
        OpenSslExpect(attackerKey != nullptr, "can not generate attacker key");
        Certificate forgedSigner = createForgedOcspSignerClaimingIssuer(certificateCA, attackerKey);

        OcspCertidPtr certId(OCSP_cert_to_id(nullptr, certificate.toX509(), certificateCA.toX509()));
        const MockOcsp::CertificatePair goodPair{
            .certificate = certificate,
            .issuer = certificateCA,
            .testMode = MockOcsp::CertificateOcspTestMode::SUCCESS};
        return MockOcsp::create(certId.get(), {goodPair}, forgedSigner, attackerKey).toDer();
    }
}


/**
 * Security regression test (OCSP signer is not verified against its claimed issuer CA).
 *
 * The certificate is REVOKED according to the real OCSP responder. An attacker holding the revoked certificate
 * provides an OCSP response `good`, signed by a certificate which only copies issuer DN + AuthorityKeyIdentifier of
 * the real BNetzA-VL CA, but was never signed by that CA.
 * The forged OCSP response must be rejected.
 */
TEST_F(TslManagerTest, forgedOcspSignerCopyingIssuerAndAki_Rejected)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    const Certificate certificateCA = getCACert(sub_ca1_ec);

    // the real OCSP responder knows the certificate as REVOKED
    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {}, {}, {{ocspUrl, {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::REVOKED}}}});

    // control: without the forged response the certificate is correctly rejected
    ASSERT_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES},
                                            TslTestHelper::getDefaultTestOcspCheckDescriptor()),
                 TslError);

    auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
    checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_ONLY;
    checkDescriptor.providedOcspResponse =
        OcspHelper::stringToOcspResponse(createForgedGoodOcspResponse(certificate, certificateCA));
    ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

    // the forged signer was not issued by the CA, the response must be rejected because of its signer
    EXPECT_TSL_ERROR_THROW(
        manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor),
        {TslErrorCode::OCSP_SIGNATURE_ERROR},
        HttpStatus::BadRequest);
}


/**
 * Same attack, but checks that the forged `good` response does not end up in the process-wide OCSP cache
 * where it would poison later checks of the (revoked) certificate.
 */
TEST_F(TslManagerTest, forgedOcspSignerCopyingIssuerAndAki_DoesNotPoisonCache)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    const Certificate certificateCA = getCACert(sub_ca1_ec);

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {}, {}, {{ocspUrl, {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::REVOKED}}}});

    // this mode caches the provided response if it is considered valid
    auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
    checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_OR_CACHE_REQUEST_IF_INVALID;
    checkDescriptor.providedOcspResponse =
        OcspHelper::stringToOcspResponse(createForgedGoodOcspResponse(certificate, certificateCA));
    ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

    try
    {
        manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor);
    }
    catch (const TslError&)
    {
        // expected for a revoked certificate
    }

    auto cachedOnly = TslTestHelper::getDefaultTestOcspCheckDescriptor();
    cachedOnly.mode = OcspCheckDescriptor::CACHED_ONLY;
    try
    {
        const auto cached = manager->getCertificateOcspResponse(TslMode::BNA, x509Certificate,
                                                                {CertificateType::C_HP_QES}, cachedOnly);
        EXPECT_NE(CertificateStatus::good, cached.status.certificateStatus)
            << "VULNERABLE: forged OCSP 'good' response was cached";
    }
    catch (const TslError&)
    {
        // nothing in the cache is fine as well
    }
}


namespace
{
    /// Issues a certificate for `subjectKey` that is really signed by `issuerKey`.
    /// CA certificates get basicConstraints CA:TRUE, others get the key usage `keyUsage` and the extended key usage
    /// `extendedKeyUsage` (each extension is omitted if it is empty).
    Certificate issueCertificate(const std::string& commonName,
                                 shared_EVP_PKEY& subjectKey,
                                 Certificate& issuer,
                                 shared_EVP_PKEY& issuerKey,
                                 bool isCa,
                                 const std::string& extendedKeyUsage = "OCSPSigning",
                                 const std::string& keyUsage = "critical,digitalSignature")
    {
        shared_X509 issuerX509 = issuer.toX509();
        shared_X509 cert = shared_X509::make(X509_new());
        OpenSslExpect(cert != nullptr, "can not create X509");
        X509_set_version(cert.get(), 2);
        ASN1_INTEGER_set(X509_get_serialNumber(cert.get()), isCa ? 0x5001 : 0x5002);
        X509_gmtime_adj(X509_getm_notBefore(cert.get()), -3600);
        X509_gmtime_adj(X509_getm_notAfter(cert.get()), 24L * 3600L);
        OpenSslExpect(X509_set_pubkey(cert.get(), subjectKey.get()) == 1, "can not set public key");

        X509_NAME* subject = X509_get_subject_name(cert.get());
        X509_NAME_add_entry_by_txt(subject, "C", MBSTRING_ASC, reinterpret_cast<const unsigned char*>("DE"), -1, -1, 0);
        X509_NAME_add_entry_by_txt(subject, "CN", MBSTRING_ASC,
                                   reinterpret_cast<const unsigned char*>(commonName.c_str()), -1, -1, 0);
        OpenSslExpect(X509_set_issuer_name(cert.get(), X509_get_subject_name(issuerX509.get())) == 1,
                      "can not set issuer name");

        X509V3_CTX ctx;
        X509V3_set_ctx(&ctx, issuerX509.get(), cert.get(), nullptr, nullptr, 0);
        const auto addExtension = [&](int nid, const char* value)
        {
            std::unique_ptr<X509_EXTENSION, decltype(&X509_EXTENSION_free)> extension(
                X509V3_EXT_conf_nid(nullptr, &ctx, nid, value), X509_EXTENSION_free);
            OpenSslExpect(extension != nullptr, "can not create extension");
            OpenSslExpect(X509_add_ext(cert.get(), extension.get(), -1) == 1, "can not add extension");
        };
        addExtension(NID_subject_key_identifier, "hash");
        addExtension(NID_authority_key_identifier, "keyid:always");
        if (isCa)
        {
            addExtension(NID_basic_constraints, "critical,CA:TRUE");
            addExtension(NID_key_usage, "critical,keyCertSign,cRLSign");
        }
        else
        {
            if (! keyUsage.empty())
            {
                addExtension(NID_key_usage, keyUsage.c_str());
            }
            if (! extendedKeyUsage.empty())
            {
                addExtension(NID_ext_key_usage, extendedKeyUsage.c_str());
            }
        }

        OpenSslExpect(X509_sign(cert.get(), issuerKey.get(), EVP_sha256()) > 0, "can not sign certificate");
        return Certificate(std::move(cert));
    }

    /// Creates a good OCSP response for `certificate` signed by a legitimate OCSP signer, that is
    /// issued by an intermediate CA, which in turn is issued by `certificateCA`.
    struct IntermediateCaScenario
    {
        Certificate intermediateCa;
        std::string ocspResponse;
    };

    IntermediateCaScenario createOcspResponseSignedViaIntermediateCa(const Certificate& certificate,
                                                                     Certificate& certificateCA,
                                                                     const std::string& caKeyPem,
                                                                     const std::string& signerExtendedKeyUsage = "OCSPSigning",
                                                                     const std::string& signerKeyUsage = "critical,digitalSignature")
    {
        auto caKey = EllipticCurveUtils::pemToPrivatePublicKeyPair(SafeString{std::string{caKeyPem}});
        auto intermediateKey = shared_EVP_PKEY::make(EVP_EC_gen("P-256"));
        auto signerKey = shared_EVP_PKEY::make(EVP_EC_gen("P-256"));
        OpenSslExpect(intermediateKey != nullptr && signerKey != nullptr, "can not generate keys");

        Certificate intermediate = issueCertificate("Intermediate CA", intermediateKey, certificateCA, caKey, true);
        Certificate signer = issueCertificate("OCSP Signer of Intermediate CA", signerKey, intermediate,
                                              intermediateKey, false, signerExtendedKeyUsage, signerKeyUsage);

        OcspCertidPtr certId(OCSP_cert_to_id(nullptr, certificate.toX509(), certificateCA.toX509()));
        const MockOcsp::CertificatePair goodPair{.certificate = certificate,
                                                 .issuer = certificateCA,
                                                 .testMode = MockOcsp::CertificateOcspTestMode::SUCCESS};
        return {std::move(intermediate), MockOcsp::create(certId.get(), {goodPair}, signer, signerKey).toDer()};
    }
}


/**
 * The OCSP signer is issued by an intermediate CA which is NOT listed in the BNetzA-VL (only its parent is).
 * The signer is looked up by its direct issuer, so it can not be found and the response is rejected.
 */
TEST_F(TslManagerTest, ocspSignerIssuedByIntermediateCaNotInTrustStore_Rejected)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    Certificate certificateCA = getCACert(sub_ca1_ec);

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {}, {}, {{ocspUrl, {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

    auto scenario = createOcspResponseSignedViaIntermediateCa(
        certificate, certificateCA, resourceManager.getStringResource("test/generated_pki/sub_ca1_ec/private/ca_key.pem"));

    auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
    checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_ONLY;
    checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(scenario.ocspResponse);
    ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

    EXPECT_TSL_ERROR_THROW(
        manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor),
        {TslErrorCode::OCSP_CERT_MISSING},
        HttpStatus::BadRequest);
}


/**
 * Same as above, but the intermediate CA is listed in the BNetzA-VL: the signer is issued by it and accepted.
 */
TEST_F(TslManagerTest, ocspSignerIssuedByIntermediateCaInTrustStore_Success)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    Certificate certificateCA = getCACert(sub_ca1_ec);

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {}, {}, {{ocspUrl, {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

    auto scenario = createOcspResponseSignedViaIntermediateCa(
        certificate, certificateCA, resourceManager.getStringResource("test/generated_pki/sub_ca1_ec/private/ca_key.pem"));

    std::weak_ptr<TslManager> mgrWeakPtr{manager};
    manager->addPostUpdateHook([mgrWeakPtr, intermediate = scenario.intermediateCa] {
        auto tslManager = mgrWeakPtr.lock();
        if (! tslManager)
            return;
        TslTestHelper::addCaCertificateToTrustStore(intermediate, *tslManager, TslMode::BNA);
    });

    auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
    checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_ONLY;
    checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(scenario.ocspResponse);
    ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

    EXPECT_NO_THROW(
        manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor));
}


namespace
{
    /// Copies `leaf` (all extensions, subject, key), but re-issues it under `issuer`: new issuer DN, new AKI,
    /// signed with `issuerKey`.
    Certificate reissueLeafUnderIssuer(const Certificate& leaf, Certificate& issuer, shared_EVP_PKEY& issuerKey)
    {
        shared_X509 issuerX509 = issuer.toX509();
        shared_X509 reissued = shared_X509::make(X509_dup(leaf.toX509().get()));
        OpenSslExpect(reissued != nullptr, "can not duplicate certificate");
        OpenSslExpect(X509_set_issuer_name(reissued.get(), X509_get_subject_name(issuerX509.get())) == 1,
                      "can not set issuer name");
        const int akiIndex = X509_get_ext_by_NID(reissued.get(), NID_authority_key_identifier, -1);
        if (akiIndex >= 0)
        {
            X509_EXTENSION_free(X509_delete_ext(reissued.get(), akiIndex));
        }
        X509V3_CTX ctx;
        X509V3_set_ctx(&ctx, issuerX509.get(), reissued.get(), nullptr, nullptr, 0);
        std::unique_ptr<X509_EXTENSION, decltype(&X509_EXTENSION_free)> aki(
            X509V3_EXT_conf_nid(nullptr, &ctx, NID_authority_key_identifier, "keyid:always"), X509_EXTENSION_free);
        OpenSslExpect(aki != nullptr && X509_add_ext(reissued.get(), aki.get(), -1) == 1, "can not set AKI");
        OpenSslExpect(X509_sign(reissued.get(), issuerKey.get(), EVP_sha256()) > 0, "can not sign certificate");
        return Certificate(std::move(reissued));
    }
}


/**
 * RFC 6960, 4.2.2.2, criterion 2, with an intermediate CA that is NOT listed in the BNetzA-VL (its issuer is):
 * the leaf certificate and the OCSP response are both signed by this intermediate CA.
 * The leaf is rejected before its OCSP response is evaluated, because its issuer is not in the trust store.
 */
TEST_F(TslManagerTest, leafAndOcspResponseSignedByUnlistedIntermediateCa_Rejected)
{
    const Certificate originalLeaf = getCert(sub_ca1_ec, qes_cert1_ec);
    Certificate listedCa = getCACert(sub_ca1_ec);
    const std::string caKeyPem = resourceManager.getStringResource("test/generated_pki/sub_ca1_ec/private/ca_key.pem");
    auto caKey = EllipticCurveUtils::pemToPrivatePublicKeyPair(SafeString{std::string{caKeyPem}});
    auto intermediateKey = shared_EVP_PKEY::make(EVP_EC_gen("P-256"));
    OpenSslExpect(intermediateKey != nullptr, "can not generate key");

    // intermediate CA below the listed CA, not listed itself
    Certificate intermediate = issueCertificate("Intermediate CA", intermediateKey, listedCa, caKey, true);
    // leaf issued by the intermediate CA
    const Certificate leaf = reissueLeafUnderIssuer(originalLeaf, intermediate, intermediateKey);
    X509Certificate x509Leaf = X509Certificate::createFromBase64(leaf.toBase64Der());
    ASSERT_TRUE(x509Leaf.signatureIsValidAndWasSignedBy(X509Certificate::createFromBase64(intermediate.toBase64Der())));

    // the OCSP response is signed directly by the intermediate CA (the issuer of the leaf), criterion 2
    OcspCertidPtr certId(OCSP_cert_to_id(nullptr, leaf.toX509(), intermediate.toX509()));
    const MockOcsp::CertificatePair goodPair{.certificate = leaf,
                                             .issuer = intermediate,
                                             .testMode = MockOcsp::CertificateOcspTestMode::SUCCESS};

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {}, {}, {{ocspUrl, {goodPair}}});

    auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
    checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_ONLY;
    checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(
        MockOcsp::create(certId.get(), {goodPair}, intermediate, intermediateKey).toDer());
    ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

    EXPECT_TSL_ERROR_THROW(
        manager->verifyCertificate(TslMode::BNA, x509Leaf, {CertificateType::C_HP_QES}, checkDescriptor),
        {TslErrorCode::CA_CERT_MISSING},
        HttpStatus::BadRequest);
}


/**
 * Isolates the OCSP signer check of the scenario above: a certificate of the listed CA, but the OCSP response is
 * signed by an unlisted intermediate CA. The intermediate CA is found through its own issuer (the listed CA), but
 * it is not an OCSP responder certificate (no id-kp-OCSPSigning), and it is not the issuer of the certificate
 * in question either, so the response is rejected.
 */
TEST_F(TslManagerTest, ocspResponseSignedByUnlistedIntermediateCaWithoutOcspSigning_Rejected)
{
    const Certificate leaf = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Leaf = X509Certificate::createFromBase64(leaf.toBase64Der());
    Certificate listedCa = getCACert(sub_ca1_ec);
    const std::string caKeyPem = resourceManager.getStringResource("test/generated_pki/sub_ca1_ec/private/ca_key.pem");
    auto caKey = EllipticCurveUtils::pemToPrivatePublicKeyPair(SafeString{std::string{caKeyPem}});
    auto intermediateKey = shared_EVP_PKEY::make(EVP_EC_gen("P-256"));
    OpenSslExpect(intermediateKey != nullptr, "can not generate key");
    Certificate intermediate = issueCertificate("Intermediate CA", intermediateKey, listedCa, caKey, true);

    OcspCertidPtr certId(OCSP_cert_to_id(nullptr, leaf.toX509(), listedCa.toX509()));
    const MockOcsp::CertificatePair goodPair{.certificate = leaf,
                                             .issuer = listedCa,
                                             .testMode = MockOcsp::CertificateOcspTestMode::SUCCESS};

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {}, {}, {{ocspUrl, {goodPair}}});

    auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
    checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_ONLY;
    checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(
        MockOcsp::create(certId.get(), {goodPair}, intermediate, intermediateKey).toDer());
    ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

    EXPECT_TSL_ERROR_THROW(
        manager->verifyCertificate(TslMode::BNA, x509Leaf, {CertificateType::C_HP_QES}, checkDescriptor),
        {TslErrorCode::WRONG_EXTENDEDKEYUSAGE},
        HttpStatus::BadRequest);
}


/**
 * RFC 6960, 4.2.2.2, criterion 3: the OCSP signer, which is issued by a CA from the BNetzA-VL, must include
 * id-kp-OCSPSigning in its extended key usage. Further usages are permitted, a missing extension, other usages
 * only, or usages unknown to OpenSSL only are not.
 */
TEST_F(TslManagerTest, ocspSignerExtendedKeyUsage)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    const std::string caKeyPem = resourceManager.getStringResource("test/generated_pki/sub_ca1_ec/private/ca_key.pem");

    struct TestCase
    {
        std::string extendedKeyUsage;
        bool accepted;
    };
    const std::vector<TestCase> testCases{{"OCSPSigning", true},
                                          {"OCSPSigning,clientAuth", true},
                                          {"OCSPSigning,1.2.3.4", true},
                                          {"clientAuth", false},
                                          {"anyExtendedKeyUsage", false},
                                          {"1.2.3.4", false},
                                          {"", false}};

    for (const auto& testCase : testCases)
    {
        SCOPED_TRACE("extendedKeyUsage=[" + testCase.extendedKeyUsage + "]");
        Certificate certificateCA = getCACert(sub_ca1_ec);
        std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
            {}, {}, {{ocspUrl, {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

        auto scenario = createOcspResponseSignedViaIntermediateCa(certificate, certificateCA, caKeyPem,
                                                                  testCase.extendedKeyUsage);
        std::weak_ptr<TslManager> mgrWeakPtr{manager};
        manager->addPostUpdateHook([mgrWeakPtr, intermediate = scenario.intermediateCa] {
            auto tslManager = mgrWeakPtr.lock();
            if (! tslManager)
                return;
            TslTestHelper::addCaCertificateToTrustStore(intermediate, *tslManager, TslMode::BNA);
        });

        auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
        checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_ONLY;
        checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(scenario.ocspResponse);
        ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

        if (testCase.accepted)
        {
            EXPECT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES},
                                                       checkDescriptor));
        }
        else
        {
            EXPECT_TSL_ERROR_THROW(
                manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor),
                {TslErrorCode::WRONG_EXTENDEDKEYUSAGE},
                HttpStatus::BadRequest);
        }
    }
}


/**
 * RFC 5280, 4.2.1.12: key usage and extended key usage must both be consistent with the purpose. If the key usage
 * extension of the OCSP signer is present, it must permit signing (digitalSignature or nonRepudiation), independent
 * of id-kp-OCSPSigning being present. A missing key usage extension does not restrict the usage.
 */
TEST_F(TslManagerTest, ocspSignerKeyUsage)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    const std::string caKeyPem = resourceManager.getStringResource("test/generated_pki/sub_ca1_ec/private/ca_key.pem");

    struct TestCase
    {
        std::string keyUsage;
        bool accepted;
    };
    const std::vector<TestCase> testCases{{"critical,digitalSignature", true},
                                          {"digitalSignature", true},
                                          {"critical,nonRepudiation", true},
                                          {"critical,digitalSignature,keyEncipherment", true},
                                          {"", true},
                                          {"critical,keyEncipherment", false},
                                          {"keyAgreement", false},
                                          {"critical,keyCertSign,cRLSign", false}};

    for (const auto& testCase : testCases)
    {
        SCOPED_TRACE("keyUsage=[" + testCase.keyUsage + "]");
        Certificate certificateCA = getCACert(sub_ca1_ec);
        std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
            {}, {}, {{ocspUrl, {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

        auto scenario = createOcspResponseSignedViaIntermediateCa(certificate, certificateCA, caKeyPem,
                                                                  "OCSPSigning", testCase.keyUsage);
        std::weak_ptr<TslManager> mgrWeakPtr{manager};
        manager->addPostUpdateHook([mgrWeakPtr, intermediate = scenario.intermediateCa] {
            auto tslManager = mgrWeakPtr.lock();
            if (! tslManager)
                return;
            TslTestHelper::addCaCertificateToTrustStore(intermediate, *tslManager, TslMode::BNA);
        });

        auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
        checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_ONLY;
        checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(scenario.ocspResponse);
        ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

        if (testCase.accepted)
        {
            EXPECT_NO_THROW(manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES},
                                                       checkDescriptor));
        }
        else
        {
            EXPECT_TSL_ERROR_THROW(
                manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor),
                {TslErrorCode::WRONG_KEYUSAGE},
                HttpStatus::BadRequest);
        }
    }
}


/**
 * RFC 6960, 4.2.2.2: an OCSP response may be signed directly by the CA that issued the certificate in question,
 * in this case the CA certificate does not need to contain id-kp-OCSPSigning.
 */
TEST_F(TslManagerTest, ocspResponseSignedDirectlyByIssuingCa_Success)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    Certificate certificateCA = getCACert(sub_ca1_ec);
    ASSERT_FALSE(X509Certificate::createFromBase64(certificateCA.toBase64Der())
                     .checkExtendedKeyUsage({ExtendedKeyUsage::ocspSign}))
        << "precondition: the CA certificate must not contain id-kp-OCSPSigning";

    const SafeString caKeyPem{std::string{resourceManager.getStringResource("test/generated_pki/sub_ca1_ec/private/ca_key.pem")}};
    auto caKey = EllipticCurveUtils::pemToPrivatePublicKeyPair(caKeyPem);

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>(
        {}, {}, {{ocspUrl, {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::SUCCESS}}}});

    OcspCertidPtr certId(OCSP_cert_to_id(nullptr, certificate.toX509(), certificateCA.toX509()));
    const MockOcsp::CertificatePair goodPair{.certificate = certificate,
                                             .issuer = certificateCA,
                                             .testMode = MockOcsp::CertificateOcspTestMode::SUCCESS};

    auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
    checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_ONLY;
    checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(
        MockOcsp::create(certId.get(), {goodPair}, certificateCA, caKey).toDer());
    ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

    EXPECT_NO_THROW(
        manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor));
}


namespace
{
    struct OcspSignerCertificateOptions
    {
        std::string keyUsage = "critical,digitalSignature";
        long notBeforeOffset = -3600;
        long notAfterOffset = 24L * 3600L;
        std::optional<bool> unknownExtensionCritical = std::nullopt;
    };
}


// Additional signer-validation coverage: unlike the original ERP-39756 forgery, these responders really are CA-issued.
// Uses PROVIDED_ONLY to isolate signer validation from OCSP fallback/cache, except in the explicit cache tests.
class BnaOcspSignerTest : public TslManagerTest
{
public:
    void SetUp() override
    {
        TslManagerTest::SetUp();
        ASSERT_NE(signerKey, nullptr);
        manager = TslTestHelper::createTslManager<TslManager>(
            {}, {}, {{ocspUrl, {{certificate, certificateCA, MockOcsp::CertificateOcspTestMode::REVOKED}}}});
    }

    Certificate makeSigner(const OcspSignerCertificateOptions& options = {})
    {
        Certificate signer = issueCertificate("OCSP signer regression test", signerKey, certificateCA, caKey, false);
        auto x509 = signer.toX509();
        const int keyUsageIndex = X509_get_ext_by_NID(x509.get(), NID_key_usage, -1);
        OpenSslExpect(keyUsageIndex >= 0, "key usage extension missing in test certificate");
        X509_EXTENSION_free(X509_delete_ext(x509.get(), keyUsageIndex));

        X509V3_CTX ctx;
        X509V3_set_ctx(&ctx, certificateCA.toX509().get(), x509.get(), nullptr, nullptr, 0);
        std::unique_ptr<X509_EXTENSION, decltype(&X509_EXTENSION_free)> keyUsage(
            X509V3_EXT_conf_nid(nullptr, &ctx, NID_key_usage, options.keyUsage.c_str()), X509_EXTENSION_free);
        OpenSslExpect(keyUsage != nullptr && X509_add_ext(x509.get(), keyUsage.get(), -1) == 1,
                      "can not set test key usage");

        OpenSslExpect(X509_gmtime_adj(X509_getm_notBefore(x509.get()), options.notBeforeOffset) != nullptr,
                      "can not set test notBefore");
        OpenSslExpect(X509_gmtime_adj(X509_getm_notAfter(x509.get()), options.notAfterOffset) != nullptr,
                      "can not set test notAfter");
        if (options.unknownExtensionCritical.has_value())
        {
            // Same unknown OID and valid DER NULL value in both cases; only the critical bit differs.
            const char* value = *options.unknownExtensionCritical ? "critical,DER:05:00" : "DER:05:00";
            std::unique_ptr<X509_EXTENSION, decltype(&X509_EXTENSION_free)> extension(
                X509V3_EXT_nconf(nullptr, &ctx, "1.2.3.4.5.6.7", value), X509_EXTENSION_free);
            OpenSslExpect(extension != nullptr && X509_add_ext(x509.get(), extension.get(), -1) == 1,
                          "can not add unknown test extension");
        }
        OpenSslExpect(X509_sign(x509.get(), caKey.get(), EVP_sha256()) > 0, "can not sign test responder certificate");
        // Discard OpenSSL's cached extension data after changing the certificate.
        return Certificate::fromBinaryDer(signer.toBinaryDer());
    }

    void checkSignerPreconditions(const Certificate& signer, bool validNow = true)
    {
        const auto x509Signer = X509Certificate::createFromBase64(signer.toBase64Der());
        const auto x509Ca = X509Certificate::createFromBase64(certificateCA.toBase64Der());
        ASSERT_TRUE(x509Signer.signatureIsValidAndWasSignedBy(x509Ca));
        ASSERT_EQ(x509Signer.getIssuer(), x509Ca.getSubject());
        ASSERT_EQ(x509Signer.getAuthorityKeyIdentifier(), x509Ca.getSubjectKeyIdentifier());
        ASSERT_TRUE(x509Signer.hasExtendedKeyUsage(ExtendedKeyUsage::ocspSign));
        ASSERT_EQ(x509Signer.checkValidityPeriod(), validNow);
    }

    OcspCheckDescriptor providedResponse(Certificate& signer)
    {
        const OcspCertidPtr certId(OCSP_cert_to_id(nullptr, certificate.toX509(), certificateCA.toX509()));
        OpenSslExpect(certId != nullptr, "can not create test certificate id");
        const MockOcsp::CertificatePair goodPair{.certificate = certificate,
                                                 .issuer = certificateCA,
                                                 .testMode = MockOcsp::CertificateOcspTestMode::SUCCESS};
        auto descriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();
        descriptor.mode = OcspCheckDescriptor::PROVIDED_ONLY;
        descriptor.providedOcspResponse =
            OcspHelper::stringToOcspResponse(MockOcsp::create(certId.get(), {goodPair}, signer, signerKey).toDer());
        OpenSslExpect(descriptor.providedOcspResponse != nullptr, "can not parse test OCSP response");
        const std::unique_ptr<OCSP_BASICRESP, decltype(&OCSP_BASICRESP_free)> basicResponse(
            OCSP_response_get1_basic(descriptor.providedOcspResponse.get()), OCSP_BASICRESP_free);
        OpenSslExpect(basicResponse != nullptr &&
                          OCSP_basic_verify(basicResponse.get(), nullptr, nullptr, OCSP_NOVERIFY) == 1,
                      "test OCSP response must have a valid signature before signer authorization is checked");
        return descriptor;
    }

    void verify(const OcspCheckDescriptor& descriptor)
    {
        manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, descriptor);
    }

    void checkInvalidSignerDoesNotPoisonCache(Certificate& signer)
    {
        auto descriptor = providedResponse(signer);
        descriptor.mode = OcspCheckDescriptor::PROVIDED_OR_CACHE_REQUEST_IF_INVALID;
        // Reject the supplied 'good' response, fall back to the honest responder, and retain its REVOKED status.
        EXPECT_THROW(verify(descriptor), TslError);

        auto cachedOnly = TslTestHelper::getDefaultTestOcspCheckDescriptor();
        cachedOnly.mode = OcspCheckDescriptor::CACHED_ONLY;
        EXPECT_TSL_ERROR_THROW(verify(cachedOnly), {TslErrorCode::CERT_REVOKED}, HttpStatus::BadRequest);
    }

    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    const X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());
    Certificate certificateCA = getCACert(sub_ca1_ec);
    shared_EVP_PKEY caKey = EllipticCurveUtils::pemToPrivatePublicKeyPair(
        SafeString{std::string{resourceManager.getStringResource("test/generated_pki/sub_ca1_ec/private/ca_key.pem")}});
    shared_EVP_PKEY signerKey = shared_EVP_PKEY::make(EVP_EC_gen("P-256"));
    std::shared_ptr<TslManager> manager;
};


namespace
{
    struct OcspSignerKeyUsageCase
    {
        const char* name;
        const char* keyUsage;
        bool accepted;
    };
}

class BnaOcspSignerKeyUsageTest : public BnaOcspSignerTest, public testing::WithParamInterface<OcspSignerKeyUsageCase>
{
};

TEST_P(BnaOcspSignerKeyUsageTest, enforcesSigningUsage)
{
    const auto& testCase = GetParam();
    auto signer = makeSigner({.keyUsage = testCase.keyUsage});
    ASSERT_NO_FATAL_FAILURE(checkSignerPreconditions(signer));
    const auto descriptor = providedResponse(signer);
    if (testCase.accepted)
    {
        EXPECT_NO_THROW(verify(descriptor));
    }
    else
    {
        EXPECT_TSL_ERROR_THROW(verify(descriptor), {TslErrorCode::WRONG_KEYUSAGE}, HttpStatus::BadRequest);
    }
}

// Both digitalSignature and the nonRepudiation usage of gematik OCSP signer profiles permit signatures.
// Absence of KeyUsage is deliberately not assigned a policy here; these cases concern explicit restrictions.
INSTANTIATE_TEST_SUITE_P(
    KeyUsage, BnaOcspSignerKeyUsageTest,
    testing::Values(OcspSignerKeyUsageCase{"DigitalSignature", "critical,digitalSignature", true},
                    OcspSignerKeyUsageCase{"NonRepudiation", "critical,nonRepudiation", true},
                    OcspSignerKeyUsageCase{"BothSigningUsages", "critical,digitalSignature,nonRepudiation", true},
                    OcspSignerKeyUsageCase{"SigningAndEncipherment", "critical,digitalSignature,keyEncipherment", true},
                    OcspSignerKeyUsageCase{"KeyEnciphermentOnly", "critical,keyEncipherment", false},
                    OcspSignerKeyUsageCase{"KeyAgreementOnly", "critical,keyAgreement", false},
                    OcspSignerKeyUsageCase{"CrlSignOnly", "critical,cRLSign", false},
                    OcspSignerKeyUsageCase{"KeyCertSignOnly", "critical,keyCertSign", false}),
    [](const testing::TestParamInfo<OcspSignerKeyUsageCase>& info)
    {
        return info.param.name;
    });


TEST_F(BnaOcspSignerTest, unknownCriticalSignerExtension_Rejected)
{
    auto signer = makeSigner({.unknownExtensionCritical = true});
    ASSERT_NO_FATAL_FAILURE(checkSignerPreconditions(signer));
    ASSERT_NE(X509_get_extension_flags(signer.toX509().get()) & EXFLAG_CRITICAL, 0u);
    const auto descriptor = providedResponse(signer);
    // The precise error code is intentionally left open for the additional validation to define.
    EXPECT_THROW(verify(descriptor), TslError);
}


TEST_F(BnaOcspSignerTest, unknownNonCriticalSignerExtension_Accepted)
{
    auto signer = makeSigner({.unknownExtensionCritical = false});
    ASSERT_NO_FATAL_FAILURE(checkSignerPreconditions(signer));
    ASSERT_EQ(X509_get_extension_flags(signer.toX509().get()) & EXFLAG_CRITICAL, 0u);
    const auto descriptor = providedResponse(signer);
    EXPECT_NO_THROW(verify(descriptor));
}


TEST_F(BnaOcspSignerTest, expiredSignerCertificate_Rejected)
{
    auto validSigner = makeSigner();
    ASSERT_NO_THROW(verify(providedResponse(validSigner)));
    auto signer = makeSigner({.notBeforeOffset = -7200, .notAfterOffset = -3600});
    ASSERT_NO_FATAL_FAILURE(checkSignerPreconditions(signer, false));
    const auto descriptor = providedResponse(signer);
    // lookupCaCertificate() may reject the invalid time before the explicit OCSP signer time check is reached.
    EXPECT_THROW(verify(descriptor), TslError);
}


TEST_F(BnaOcspSignerTest, notYetValidSignerCertificate_Rejected)
{
    auto validSigner = makeSigner();
    ASSERT_NO_THROW(verify(providedResponse(validSigner)));
    auto signer = makeSigner({.notBeforeOffset = 3600, .notAfterOffset = 7200});
    ASSERT_NO_FATAL_FAILURE(checkSignerPreconditions(signer, false));
    const auto descriptor = providedResponse(signer);
    EXPECT_THROW(verify(descriptor), TslError);
}


TEST_F(BnaOcspSignerTest, validSignerWithTamperedResponseSignature_Rejected)
{
    auto signer = makeSigner();
    ASSERT_NO_FATAL_FAILURE(checkSignerPreconditions(signer));
    auto descriptor = providedResponse(signer);
    ASSERT_NO_THROW(verify(descriptor));

    const std::unique_ptr<OCSP_BASICRESP, decltype(&OCSP_BASICRESP_free)> basicResponse(
        OCSP_response_get1_basic(descriptor.providedOcspResponse.get()), OCSP_BASICRESP_free);
    ASSERT_NE(basicResponse, nullptr);
    const auto* signature = OCSP_resp_get0_signature(basicResponse.get());
    ASSERT_NE(signature, nullptr);
    ASSERT_GT(ASN1_STRING_length(signature), 0);
    // Change only the signature bytes, not the signer certificate or the status/timestamps/CertID.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
    std::span<unsigned char>{const_cast<unsigned char*>(ASN1_STRING_get0_data(signature)),
                             static_cast<size_t>(ASN1_STRING_length(signature))}
        .front() ^= 1;
    descriptor.providedOcspResponse =
        OcspResponsePtr(OCSP_response_create(OCSP_RESPONSE_STATUS_SUCCESSFUL, basicResponse.get()));
    ASSERT_NE(descriptor.providedOcspResponse, nullptr);
    EXPECT_TSL_ERROR_THROW(verify(descriptor), {TslErrorCode::OCSP_SIGNATURE_ERROR}, HttpStatus::BadRequest);
}


TEST_F(BnaOcspSignerTest, signerWithNonSigningKeyUsage_DoesNotPoisonCache)
{
    auto signer = makeSigner({.keyUsage = "critical,keyEncipherment"});
    ASSERT_NO_FATAL_FAILURE(checkSignerPreconditions(signer));
    ASSERT_NO_FATAL_FAILURE(checkInvalidSignerDoesNotPoisonCache(signer));
}


TEST_F(BnaOcspSignerTest, signerWithUnknownCriticalExtension_DoesNotPoisonCache)
{
    auto signer = makeSigner({.unknownExtensionCritical = true});
    ASSERT_NO_FATAL_FAILURE(checkSignerPreconditions(signer));
    ASSERT_NO_FATAL_FAILURE(checkInvalidSignerDoesNotPoisonCache(signer));
}


/**
 * Test the download of the TSL followed by the BNA download.
 * To test, adjust template_TSL_valid.xml to point to the download server in ServiceSupplyPoint and
 * make both XML files accessible, TSL with HTTP, BNA-TSL via HTTPS, using the TSL root store.
 * The sha2 files are not downloaded on initial update, but during updateTrustStoresOnDemand().
 */
TEST_F(TslManagerTest, DISABLED_downloadBNAWithTSLStore)
{
    EnvironmentVariableGuard gurad{ConfigurationKey::TSL_INITIAL_DOWNLOAD_URL,
                                   "http://epa-as-1-mock.erp-system.svc.cluster.local:80/TSL.xml"};
    auto requestSender = std::make_shared<UrlRequestSenderMock>(
        TlsCertificateVerifier::withCustomRootCertificates(""),
        std::chrono::seconds{
            Configuration::instance().getIntValue(ConfigurationKey::HTTPCLIENT_CONNECT_TIMEOUT_SECONDS)},
        std::chrono::milliseconds{
            Configuration::instance().getIntValue(ConfigurationKey::HTTPCLIENT_RESOLVE_TIMEOUT_MILLISECONDS)});
    requestSender->setStrict(false);
    // Adding the OCSP response here requires the ocsp signer certificate to be part of the TSL
    requestSender->setOcspUrlRequestHandler(
        "http://ocsp-testref.tsl.telematik-test/ocsp",
        {{TslTestHelper::getTslSignerCertificate(), TslTestHelper::getTslSignerCACertificate(),
          MockOcsp::CertificateOcspTestMode::SUCCESS}},
        TslTestHelper::getDefaultOcspCertificate(), TslTestHelper::getDefaultOcspPrivateKey());
    auto manager = TslManager(std::move(requestSender), StaticData::getXmlValidator());
    ASSERT_NE(nullptr, manager.getTslTrustedCertificateStore(TslMode::TSL, std::nullopt).getStore());
    ASSERT_NE(nullptr, manager.getTslTrustedCertificateStore(TslMode::BNA, std::nullopt).getStore());
    manager.updateTrustStoresOnDemand();
}


TEST_F(TslManagerTest, requestOnInvalidResponse)//NOLINT(readability-function-cognitive-complexity)
{
    const Certificate certificate = getCert(sub_ca1_ec, qes_cert1_ec);
    X509Certificate x509Certificate = X509Certificate::createFromBase64(certificate.toBase64Der());

    const Certificate certificateCA = getCACert(sub_ca1_ec);

    const auto certPairValid = MockOcsp::CertificatePair{
        .certificate = certificate,
        .issuer = certificateCA,
        .testMode = MockOcsp::CertificateOcspTestMode::SUCCESS
    };

    std::shared_ptr<TslManager> manager = TslTestHelper::createTslManager<TslManager>({}, {}, {{ocspUrl, {certPairValid}}});

    OcspCertidPtr certId(OCSP_cert_to_id(nullptr, certificate.toX509(), certificateCA.toX509()));

    auto checkDescriptor = TslTestHelper::getDefaultTestOcspCheckDescriptor();

    checkDescriptor.mode = OcspCheckDescriptor::PROVIDED_OR_CACHE_REQUEST_IF_INVALID;
    auto ocspCert = TslTestHelper::getDefaultOcspCertificate();
    auto ocspKey = TslTestHelper::getDefaultOcspPrivateKey();
    const auto fingerprint = x509Certificate.getSha256FingerprintHex();
    // in this PROVIDED_OR_CACHE_REQUEST_IF_INVALID mode, an invalid provided ocsp response is allowed
    // and falling back to the cache/ocsp request
    for (auto testMode : magic_enum::enum_values<MockOcsp::CertificateOcspTestMode>())
    {
        manager->getTrustStore(TslMode::BNA).cleanCachedOcspData(fingerprint);
        if (testMode == MockOcsp::CertificateOcspTestMode::REVOKED) {
            continue;
        }
        auto certPairInvalid = certPairValid;
        certPairInvalid.testMode = testMode;
        auto response =
            MockOcsp::createWithDelegatedResponder(certId.get(), {certPairInvalid}, ocspCert, ocspKey).toDer();
        checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(response);
        ASSERT_NE(checkDescriptor.providedOcspResponse, nullptr);

        // first test with no cache
        ASSERT_NO_THROW(
            manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor));
        // response is in cache
        ASSERT_NO_THROW(
            manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor));
    }

    // fail on revoked
    {
        auto certPairInvalid = certPairValid;
        certPairInvalid.testMode = MockOcsp::CertificateOcspTestMode::REVOKED;
        auto response =
            MockOcsp::createWithDelegatedResponder(certId.get(), {certPairInvalid}, ocspCert, ocspKey).toDer();
        checkDescriptor.providedOcspResponse = OcspHelper::stringToOcspResponse(response);
        EXPECT_THROW(
            manager->verifyCertificate(TslMode::BNA, x509Certificate, {CertificateType::C_HP_QES}, checkDescriptor),
            TslError);
    }
}
