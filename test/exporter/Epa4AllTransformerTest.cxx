/*
 * (C) Copyright IBM Deutschland GmbH 2021, 2026
 * (C) Copyright IBM Corp. 2021, 2026
 * non-exclusively licensed to gematik GmbH
 */

#include "test/exporter/Epa4AllTransformerTest.hxx"
#include "erp/model/KbvPractitioner.hxx"
#include "erp/model/MedicationsAndDispenses.hxx"
#include "erp/model/Task.hxx"
#include "exporter/Epa4AllTransformer.hxx"
#include "exporter/ExporterRequirements.hxx"
#include "exporter/model/EpaMedicationTypeExtension.hxx"
#include "fhirtools/model/NumberAsStringParserWriter.hxx"
#include "fhirtools/model/erp/ErpElement.hxx"
#include "fhirtools/parser/FhirPathParser.hxx"
#include "fhirtools/repository/views/FhirResourceViewList.hxx"
#include "fhirtools/validator/FhirPathValidator.hxx"
#include "shared/fhir/Fhir.hxx"
#include "shared/fhir/FhirCanonicalizer.hxx"
#include "shared/model/KbvMedicationBase.hxx"
#include "shared/model/KbvMedicationRequest.hxx"
#include "shared/model/KbvOrganization.hxx"
#include "shared/model/MedicationDispenseId.hxx"
#include "shared/model/MedicationDispenseOperationParameters.hxx"
#include "shared/model/Patient.hxx"
#include "shared/model/ResourceFactory.hxx"
#include "test/util/ResourceManager.hxx"
#include "test/util/ResourceTemplates.hxx"
#include "test/util/StaticData.hxx"
#include "test/util/TestUtils.hxx"

#include <gtest/gtest.h>
#include <unordered_set>


namespace EpaMedicationRequest
{
// Copied over from https://gematik.github.io/api-erp/erp_epa_mapping_details/KBV_PR_ERP_Prescription%7C1.1.0_to_EPAMedicationRequest%7C1.0.2.html
// clang-format off
std::vector<std::string> propertyValuesWillBeRetained{
"MedicationRequest.authoredOn",
"MedicationRequest.basedOn",
"MedicationRequest.dispenseRequest.quantity.value",
"MedicationRequest.dispenseRequest.quantity.unit",
"MedicationRequest.dosageInstruction.0.text",
"MedicationRequest.dosageInstruction.0.timing",
"MedicationRequest.dosageInstruction.0.doseAndRate",
"MedicationRequest.dispenseRequest.expectedSupplyDuration",
"MedicationRequest.meta.id",
"MedicationRequest.meta.extension",
"MedicationRequest.meta.versionId",
"MedicationRequest.meta.lastUpdated",
"MedicationRequest.meta.source",
"MedicationRequest.meta.security",
"MedicationRequest.meta.tag",
"MedicationRequest.note",
"MedicationRequest.note.text",
"MedicationRequest.status",
"MedicationRequest.substitution.allowedBoolean",
};

std::vector<std::string> propertyValuesNotInTarget {
// Will remain empty for now, as no source information is available:
"MedicationRequest.insurance", // https://gematik.github.io/api-erp/erp_epa_mapping_details/2026_07_01/mapping-prescription-medicationrequest.html
"MedicationRequest.category",
"MedicationRequest.contained",
"MedicationRequest.courseOfTherapyType",
"MedicationRequest.detectedIssue",
"MedicationRequest.dispenseRequest.dispenseInterval",
"MedicationRequest.dispenseRequest.initialFill",
"MedicationRequest.dispenseRequest.initialFill.duration",
"MedicationRequest.dispenseRequest.initialFill.quantity",
"MedicationRequest.dispenseRequest.numberOfRepeatsAllowed",
"MedicationRequest.dispenseRequest.performer",
"MedicationRequest.dispenseRequest.validityPeriod",
"MedicationRequest.doNotPerform",
"MedicationRequest.encounter",
"MedicationRequest.eventHistory",
"MedicationRequest.groupIdentifier",
"MedicationRequest.identifier",
"MedicationRequest.implicitRules",
"MedicationRequest.instantiatesCanonical",
"MedicationRequest.instantiatesUri",
"MedicationRequest.language",
"MedicationRequest.meta.lastUpdated",
"MedicationRequest.meta.security",
"MedicationRequest.meta.source",
"MedicationRequest.meta.tag",
"MedicationRequest.note.author",
"MedicationRequest.note.time",
"MedicationRequest.performer",
"MedicationRequest.performerType",
"MedicationRequest.priority",
"MedicationRequest.priorPrescription",
"MedicationRequest.reasonCode",
"MedicationRequest.reasonReference",
"MedicationRequest.recorder",
"MedicationRequest.reported",
"MedicationRequest.statusReason",
"MedicationRequest.substitution.reason",
"MedicationRequest.supportingInformation",
"MedicationRequest.text",
// Eigenschaft und Wert(e) werden NICHT übernommen:
//A_25946.test("KBV_PR_ERP_Prescription: Keine Übernahme von \"insurance\"-Elementen");
"MedicationRequest.insurance",
// Property and value(s) will NOT be retained:
// Set by the Medication Service:
"MedicationRequest.requester.reference",
"MedicationRequest.subject.reference",
"MedicationRequest.dosageInstruction.extension"
};

// F_004.test("mapping of MedicationRequest.extension:Mehrfachverordnung to MedicationRequest.extension:multiplePrescription");
// F_005.test("Mapping von Extensions und CodeSystems ANFERP-2637");
std::vector<ExtensionMapping> mappedExtensions
{
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Multiple_Prescription", "https://gematik.de/fhir/epa-medication/StructureDefinition/multiple-prescription-extension",
std::vector<MappedValue>{{"Extension.extension.0.url", "indicator"},{"Extension.extension.1.url", "counter", true},{"Extension.extension.2.url", "period", true},{"Extension.extension.3.url", "id", true}},
std::vector<std::string>{"Extension.extension.0.valueBoolean", "Extension.extension.1.valueRatio", "Extension.extension.2.valuePeriod", "Extension.extension.3.valueIdentifier"},
std::vector<std::string>{}},
    {.sourceUrl = "http://hl7.org/fhir/5.0/StructureDefinition/extension-MedicationRequest.renderedDosageInstruction",
        .targetUrl = "http://hl7.org/fhir/5.0/StructureDefinition/extension-MedicationRequest.renderedDosageInstruction",
        .mappedValues = {}, .retainedValues = {"Extension.valueMarkdown"}, .emptyInTarget = {}, .optional = true,
        .sinceVersion = ResourceTemplates::Versions::EPA_MEDICATION_1_3_0},
    {.sourceUrl = "http://ig.fhir.de/igs/medication/StructureDefinition/GeneratedDosageInstructionsMeta",
        .targetUrl = "http://ig.fhir.de/igs/medication/StructureDefinition/GeneratedDosageInstructionsMeta",
        .mappedValues = {}, .retainedValues = {"Extension.extension.0.valueString","Extension.extension.1.valueCode"},
        .emptyInTarget = {}, .optional = true, .sinceVersion = ResourceTemplates::Versions::EPA_MEDICATION_1_3_0},
{.sourceUrl = "https://fhir.kbv.de/StructureDefinition/KBV_EX_FOR_SER",
    .targetUrl = "https://gematik.de/fhir/epa-medication/StructureDefinition/indicator-ser-extension" ,
    .mappedValues = {}, .retainedValues={"Extension.valueBoolean"}, .emptyInTarget={}, .optional=true,
    .sinceVersion = ResourceTemplates::Versions::EPA_MEDICATION_1_3_0},
{.sourceUrl = "https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Narcotic",
    .targetUrl = "https://gematik.de/fhir/epa-medication/StructureDefinition/narcotics-extension",
    .mappedValues = std::vector<MappedValue>{{"Extension.extension.0.url", "narcotics-markings", true},{"Extension.extension.1.url", "additional-information-substitutes", true}},
    .retainedValues={"Extension.extension.0.valueCoding","Extension.extension.1.valueString"}, .emptyInTarget{}, .optional=true,
    .sinceVersion = ResourceTemplates::Versions::EPA_MEDICATION_1_3_0},
{.sourceUrl = "https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Patient_ID",
    .targetUrl = "https://gematik.de/fhir/epa-medication/StructureDefinition/patient-id-extension",
    .mappedValues = {},
    .retainedValues={"Extension.valueIdentifier"}, .emptyInTarget{}, .optional=true,
    .sinceVersion = ResourceTemplates::Versions::EPA_MEDICATION_1_3_0},
{.sourceUrl = "https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Prescriber_ID",
    .targetUrl = "https://gematik.de/fhir/epa-medication/StructureDefinition/prescriber-id-extension",
    .mappedValues = {},
    .retainedValues={"Extension.valueIdenfifier"}, .emptyInTarget{}, .optional=true,
    .sinceVersion = ResourceTemplates::Versions::EPA_MEDICATION_1_3_0},
    {.sourceUrl = "https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Teratogenic",
    .targetUrl = "https://gematik.de/fhir/epa-medication/StructureDefinition/teratogenic-extension",
    .mappedValues = {{"Extension.extension.0.url", "off-label"},
        {"Extension.extension.1.url", "childbearing-potential"},
    {"Extension.extension.2.url", "security-compliance"},
    {"Extension.extension.3.url", "hand-out-information-material"},
    {"Extension.extension.4.url", "declaration-of-expertise"}},
    .retainedValues={"Extension.extension.0.valueBoolean","Extension.extension.1.valueBoolean","Extension.extension.2.valueBoolean","Extension.extension.3.valueBoolean", "Extension.extension.4.valueBoolean"},
    .emptyInTarget{}, .optional=true, .sinceVersion = ResourceTemplates::Versions::EPA_MEDICATION_1_3_0},
};

std::vector<MappedValue> mappedValues{
//A_25946.test("KBV_PR_ERP_Prescription: Setzen des Pattern \"filler-order\" für .intent");
{"MedicationRequest.intent", "filler-order"},
    //F_021.test("Add code and system defaults");
{"MedicationRequest.dispenseRequest.quantity.system", "http://unitsofmeasure.org"},
{"MedicationRequest.dispenseRequest.quantity.code", "{Package}"}
};
const std::vector<CopiedValue> copiedValues{
    {"MedicationRequest.dosageInstruction.0.patientInstruction", "MedicationRequest.dosageInstruction.0.text"}
};

// clang-format on
}

namespace EpaMedication
{
// Copied over from https://gematik.github.io/api-erp/erp_epa_mapping_details/KBV_PR_ERP_Medication_Compounding%7C1.1.0_KBV_PR_ERP_Medication_FreeText%7C1.1.0_KBV_PR_ERP_Medication_Ingredient%7C1.1.0_KBV_PR_ERP_Medication_PZN%7C1.1.0_to_EPAMedication%7C1.0.2.html
// clang-format off
std::vector<std::string> propertyValuesWillBeRetained{
"Medication.amount.denominator",
"Medication.amount.denominator.value",
"Medication.amount.numerator.code",
"Medication.amount.numerator.unit",
"Medication.batch",
"Medication.batch.expirationDate",
"Medication.batch.lotNumber",
"Medication.code.text",
"Medication.form",
// F_005.start("Medication.form.coding:kbvDarreichungsform");
"Medication.form.coding",
// F_005.finish();
"Medication.form.text",
"Medication.meta.versionId",
};

std::vector<std::string> propertyValuesNotInTarget {
"Medication.amount.denominator.code",
"Medication.amount.denominator.comparator",
"Medication.amount.denominator.system",
"Medication.amount.denominator.unit",
"Medication.amount.numerator.comparator",
"Medication.amount.numerator.value",
"Medication.form.coding.1",
"Medication.form.coding.2",
"Medication.identifier",
"Medication.implicitRules",
"Medication.language",
"Medication.manufacturer",
"Medication.manufacturer.display",
"Medication.manufacturer.identifier",
"Medication.manufacturer.reference",
"Medication.manufacturer.type",
"Medication.meta.lastUpdated",
"Medication.meta.security",
"Medication.meta.source",
"Medication.meta.tag",
"Medication.status",
"Medication.text",
    // Former F_008,F_009 data absent reasons:
    // Testing ingredient.0 and .1 hits some cases in the gematik testdata.
"Medication.ingredient.0.strength.numerator._system.extension",
"Medication.ingredient.0.strength.numerator._code.extension",
"Medication.ingredient.0.strength.denominator._system.extension",
"Medication.ingredient.0.strength.denominator._code.extension",
"Medication.ingredient.1.strength.numerator._system.extension",
"Medication.ingredient.1.strength.numerator._code.extension",
"Medication.ingredient.1.strength.denominator._system.extension",
"Medication.ingredient.1.strength.denominator._code.extension",
    // Former F_009 data absent reasons:
"Medication.ingredient.0.strength.numerator._value.extension",
"Medication.ingredient.0.strength.denominator._value.extension",
"Medication.ingredient.1.strength.numerator._value.extension",
"Medication.ingredient.1.strength.denominator._value.extension",
};

// mapped in all Medications
std::vector<ExtensionMapping> mappedExtensions{
// F_005.start("Medication.extension:drugCategory");
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Medication_Category", "https://gematik.de/fhir/epa-medication/StructureDefinition/drug-category-extension",
std::vector<MappedValue>{{.property="Extension.valueCoding.system", .targetValue="https://gematik.de/fhir/epa-medication/CodeSystem/epa-drug-category-cs"}},
std::vector<std::string>{},
std::vector<std::string>{}},
// F_005.finish();
// F_005.start("Medication.extension:isVaccine");
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Medication_Vaccine", "https://gematik.de/fhir/epa-medication/StructureDefinition/medication-id-vaccine-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
// F_005.finish();
// F_005.start("Medication.extension:normSizeCode");
{"http://fhir.de/StructureDefinition/normgroesse", "http://fhir.de/StructureDefinition/normgroesse",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
// F_005.finish();
};

// special mappings in namespaces
namespace KbvCompounding{
std::vector<ExtensionMapping> mappedExtensions
{
// F_005.start("Medication.amount.numerator.extension:totalQuantity");
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Medication_PackagingSize", "https://gematik.de/fhir/epa-medication/StructureDefinition/medication-total-quantity-formulation-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
// F_005.finish();
// F_005.start("Medication.extension:manufacturingInstructions");
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Medication_CompoundingInstruction", "https://gematik.de/fhir/epa-medication/StructureDefinition/medication-manufacturing-instructions-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
// F_005.finish();
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Medication_Ingredient_Form", "https://gematik.de/fhir/epa-medication/StructureDefinition/medication-ingredient-darreichungsform-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
// F_005.start("Medication.ingredient.strength.extension:amountText");
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Medication_Ingredient_Amount", "https://gematik.de/fhir/epa-medication/StructureDefinition/medication-ingredient-amount-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
// F_005.finish();
// F_005.start("Medication.extension:Verpackung");
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Medication_Packaging", "https://gematik.de/fhir/epa-medication/StructureDefinition/medication-formulation-packaging-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
// F_005.finish();
{"", "https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication-type-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
};
}
namespace KbvIngredient {
std::vector<ExtensionMapping> mappedExtensions{
// F_005.start("Medication.amount.numerator.extension:packagingSize");
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Medication_PackagingSize", "https://gematik.de/fhir/epa-medication/StructureDefinition/medication-packaging-size-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
// F_005.finish();
{"", "https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication-type-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}},
};
}

namespace KbvPzn {
std::vector<ExtensionMapping> mappedExtensions{
// F_005.start("Medication.amount.numerator.extension:packagingSize");
{"https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_Medication_PackagingSize", "https://gematik.de/fhir/epa-medication/StructureDefinition/medication-packaging-size-extension",
std::vector<MappedValue>{},
std::vector<std::string>{},
std::vector<std::string>{}}
// F_005.finish();
};
std::vector<MappedValue> mappedValues{
{"Medication.code.coding.0.system", "http://fhir.de/CodeSystem/ifa/pzn"}
};
}

// clang-format on
}

namespace Organization
{
// clang-format off
std::vector<std::string> propertyValuesWillBeRetained {
"Organization.telecom",
"Organization.telecom.system",
"Organization.telecom.value",
"Organization.address.use",
"Organization.address.text",
"Organization.address.line",
"Organization.address.city",
"Organization.address.state",
"Organization.address.postalCode",
"Organization.address.country",
"Organization.extension", // F_007.test("extensions retained")
};
std::vector<std::string> propertyValuesNotInTarget {
"Organization.active",
"Organization.alias",
"Organization.contact",
"Organization.contact.address",
"Organization.contact.name",
"Organization.contact.purpose",
"Organization.contact.telecom",
"Organization.contained",
"Organization.endpoint",
"Organization.extension.0",
"Organization.implicitRules",
"Organization.language",
"Organization.meta.lastUpdated",
"Organization.meta.security",
"Organization.meta.source",
"Organization.meta.tag.0.display",
"Organization.meta.tag.0.userSelected",
"Organization.meta.tag.0.version",
"Organization.partOf",
"Organization.text"
};
// F_006a.test("Defaultwerte bei Organization (provideDispensation) ANFERP-2604");
// F_006b.test("Mapping der Organization (providePrescrition) ANFERP-2604");
std::vector<MappedValue> mappedValues {
{"Organization.type.0.coding.0.system", "https://gematik.de/fhir/directory/CodeSystem/OrganizationProfessionOID"},
{"Organization.type.0.coding.0.code", std::string{profession_oid::oid_oeffentliche_apotheke}},
{"Organization.name", std::string{Epa4AllTransformerTest::organizationNameFromJwt}}
};
// clang-format on
}

// clang-format off
namespace Practitioner {
std::vector<std::string> propertyValuesWillBeRetained {
"Practitioner.name.text",
"Practitioner.name.family",
"Practitioner.name.given",
"Practitioner.name.prefix",
"Practitioner.name.suffix"
};
const std::vector<std::string> propertyValuesNotInTarget {
// F_019.test("Practitioner.qualification shall not be retained")
"Practitioner.qualification"
};


// clang-format on
}

void Epa4AllTransformerTest::checkMedicationRequest(const rapidjson::Value& source, const rapidjson::Value& target,
                                                    const model::Kvnr& kvnr)
{
    checkRetainedProperties(source, target, EpaMedicationRequest::propertyValuesWillBeRetained);
    checkPropertiesNotInTarget(target, EpaMedicationRequest::propertyValuesNotInTarget);
    checkMappedValues(target, EpaMedicationRequest::mappedValues);
    checkCopiedValues(source, target, EpaMedicationRequest::copiedValues);
    std::vector<ExtensionMapping> mappedExtensions{EpaMedicationRequest::mappedExtensions};
    checkExtensions(source, target, mappedExtensions);

    F_010.test("Das Befüllen des MedicationRequest.subject");
    std::vector<MappedValue> mappedKvnr{
        MappedValue{.property = "MedicationRequest.subject.identifier.system",
                    .targetValue = "http://fhir.de/sid/gkv/kvid-10"},
        {.property = "MedicationRequest.subject.identifier.value", .targetValue = kvnr.id()}};

    A_25946.test("KBV_PR_ERP_Prescription: Keine Übernahme von \"extension:Notdienstgebuehr\"-Elementen");
    checkExtensionRemoved(source, target, "https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_EmergencyServicesFee",
                          true);
    A_25946.test("KBV_PR_ERP_Prescription: Keine Übernahme von \"extension:Zuzahlungsstatus\"-Elementen");
    checkExtensionRemoved(source, target, "https://fhir.kbv.de/StructureDefinition/KBV_EX_FOR_StatusCoPayment", false);
    A_25946.test(
        "KBV_PR_ERP_Prescription: Keine Übernahme von \"MedicationRequest.extension:Unfallinformationen\"-Elementen");
    checkExtensionRemoved(source, target, "https://fhir.kbv.de/StructureDefinition/KBV_EX_FOR_Accident", false);

    A_25946.test(
        "KBV_PR_ERP_Prescription: Keine Übernahme von \"dosageInstruction.extension:Dosierungskennzeichen\"-Elementen");
    const rapidjson::Pointer dosageInstructionPtr{"/dosageInstruction"};
    const auto* targetDosage = dosageInstructionPtr.Get(target);
    if (targetDosage)
    {
        checkExtensionRemoved(source, *targetDosage, "https://fhir.kbv.de/StructureDefinition/KBV_EX_ERP_DosageFlag",
                              false);
    }

    validate(
        fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication-request"},
        &target);
}

void Epa4AllTransformerTest::checkMedicationCompounding(const rapidjson::Value& source, const rapidjson::Value& target)
{
    checkRetainedProperties(source, target, EpaMedication::propertyValuesWillBeRetained);
    checkPropertiesNotInTarget(target, EpaMedication::propertyValuesNotInTarget);
    auto mappedExtensions = EpaMedication::KbvCompounding::mappedExtensions;
    std::ranges::copy(EpaMedication::mappedExtensions, std::back_inserter(mappedExtensions));
    checkExtensions(source, target, mappedExtensions);
    checkMedicationIngredientArray(source, target, true);
    checkMedicationCodingArray(source, target);

    F_017.test("convert Medication.ingredient to Medication.contained");
    checkMedicationContainedArray(source, target);

    F_020.test("5.: Rezeptur ohne PZNs in Rezepturbestandteilen");
    F_020.test("6.: Rezeptur mit PZNs in Rezepturbestandteilen");
    expectEpaMedicationTypeExtension(target, model::EPAMedicationTypeExtension::ExtemporaneousPreparationCode);
    if (rapidjson::Pointer{"/ingredient/0/itemCodeableConcept/coding/0/code"}.Get(source) != nullptr)
    {
        checkContainedMedicationTypeExtensions(target, model::EPAMedicationTypeExtension::MedicinalProductPackageCode);
    }
    else
    {
        EXPECT_EQ(rapidjson::Pointer{"/contained"}.Get(target), nullptr);
    }

    A_25946.test("KBV_PR_ERP_Medication_Compounding: Keine Übernahme von \"extension:Kategorie\"-Elementen");
    checkExtensionRemoved(source, target, "https://fhir.kbv.de/StructureDefinition/KBV_EX_Base_Medication_Type", true);

    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication"},
             &target);
}

void Epa4AllTransformerTest::checkMedicationFreeText(const rapidjson::Value& source, const rapidjson::Value& target)
{
    checkRetainedProperties(source, target, EpaMedication::propertyValuesWillBeRetained);
    checkPropertiesNotInTarget(target, EpaMedication::propertyValuesNotInTarget);
    auto mappedExtensions = EpaMedication::mappedExtensions;
    checkExtensions(source, target, mappedExtensions);
    checkMedicationIngredientArray(source, target, false);
    checkMedicationCodingArray(source, target);

    F_020.test("4.: Freitextverordnung");
    expectEpaMedicationTypeExtension(target, "");

    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication"},
             &target);
}

void Epa4AllTransformerTest::checkMedicationIngredient(const rapidjson::Value& source, const rapidjson::Value& target)
{
    checkRetainedProperties(source, target, EpaMedication::propertyValuesWillBeRetained);
    checkPropertiesNotInTarget(target, EpaMedication::propertyValuesNotInTarget);
    auto mappedExtensions = EpaMedication::KbvIngredient::mappedExtensions;
    std::ranges::copy(EpaMedication::mappedExtensions, std::back_inserter(mappedExtensions));
    checkExtensions(source, target, mappedExtensions);
    checkMedicationIngredientArray(source, target, false);
    checkMedicationCodingArray(source, target);

    F_020.test("3.: Wirkstoffverordnung");
    expectEpaMedicationTypeExtension(target, model::EPAMedicationTypeExtension::MedicinalProductPackageCode);

    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication"},
             &target);
}

void Epa4AllTransformerTest::checkMedicationPzn(const rapidjson::Value& source, const rapidjson::Value& target)
{
    static const rapidjson::Pointer formCoding0CodePtr{"/form/coding/0/code"};
    auto formCode = model::NumberAsStringParserDocument::getStringValueFromValue(formCoding0CodePtr.Get(source));
    checkRetainedProperties(source, target, EpaMedication::propertyValuesWillBeRetained);
    checkPropertiesNotInTarget(target, EpaMedication::propertyValuesNotInTarget);
    auto mappedExtensions = EpaMedication::KbvPzn::mappedExtensions;
    std::ranges::copy(EpaMedication::mappedExtensions, std::back_inserter(mappedExtensions));
    if (formCode != "KPG")
    {
        mappedExtensions.emplace_back(
            "", "https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication-type-extension",
            std::vector<MappedValue>{}, std::vector<std::string>{}, std::vector<std::string>{});
    }
    checkExtensions(source, target, mappedExtensions);
    checkMedicationIngredientArray(source, target, false);

    A_25946.test("KBV_PR_ERP_Medication_PZN: Keine Übernahme von \"extension:Kategorie\"-Elementen");
    checkExtensionRemoved(source, target, "https://fhir.kbv.de/StructureDefinition/KBV_EX_Base_Medication_Type", true);

    checkMappedValues(target, EpaMedication::KbvPzn::mappedValues);

    if (formCode == "KPG")
    {
        F_020.test("2.: PZN Verordnung einer Kombipackung");
        expectEpaMedicationTypeExtension(target, "");
        // TODO: F_020.2 EPAMedicationPharmaceuticalProduct
        //checkContainedMedicationTypeExtensions(target, model::EPAMedicationTypeExtension::PharmaceuticalBiologicProductCode);
    }
    else
    {
        F_020.test("1.: PZN Verordnung");
        expectEpaMedicationTypeExtension(target, model::EPAMedicationTypeExtension::MedicinalProductPackageCode);
    }


    checkMedicationCodingArray(source, target);

    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication"},
             &target);
}

void Epa4AllTransformerTest::checkOrganization(const rapidjson::Value& source, const rapidjson::Value& target)
{

    checkRetainedProperties(source, target, Organization::propertyValuesWillBeRetained);
    checkPropertiesNotInTarget(target, Organization::propertyValuesNotInTarget);
    checkMappedValues(target, Organization::mappedValues);

    A_25946.test("Überschreiben/Setzen des \"identifier:TelematikID\" mit der idNummer aus dem ACCESS_TOKEN des "
                 "verwendeten Operationsaufrufes ");
    // F_006b.test("telematikId from access token");
    checkIdentifier(target, model::resource::naming_system::telematicID, telematikIdFromAccessToken.id(), 1);


    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/directory/StructureDefinition/OrganizationDirectory"},
             &target);
}

void Epa4AllTransformerTest::checkPractitioner(const rapidjson::Value& source, const rapidjson::Value& target)
{
    checkRetainedProperties(source, target, Practitioner::propertyValuesWillBeRetained);
    checkPropertiesNotInTarget(target, Practitioner::propertyValuesNotInTarget);

    A_25946.test("Überschreiben/Setzen der \"identifier:Telematik-ID\" des Arztes aus dem Signaturzertifikat der QES");
    F_013.test("telematikId from QES signature");
    checkIdentifier(target, model::resource::naming_system::telematicID, telematikIdFromQes.id());

    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/directory/StructureDefinition/PractitionerDirectory"},
             &target);
}

void Epa4AllTransformerTest::checkRetainedProperties(const rapidjson::Value& source, const rapidjson::Value& target,
                                                     const std::vector<std::string>& properties)
{
    std::cout << serialize(source) << "\n";
    std::cout << serialize(target) << "\n";
    for (const auto& property : properties)
    {
        const auto ptr = makePointer(property);
        const auto* sourceValue = ptr.Get(source);
        const auto* targetValue = ptr.Get(target);
        if (sourceValue)
        {
            ASSERT_TRUE(targetValue) << property;
            ASSERT_EQ(sourceValue->IsString(), targetValue->IsString());
            if (sourceValue->IsString())
            {
                EXPECT_EQ(str(*sourceValue), str(*targetValue)) << property;
            }
            else
            {
                EXPECT_EQ(serialize(*sourceValue), serialize(*targetValue)) << property;
            }
        }
    }
}
void Epa4AllTransformerTest::checkPropertiesNotInTarget(const rapidjson::Value& target,
                                                        const std::vector<std::string>& properties)
{
    for (const auto& property : properties)
    {
        const auto ptr = makePointer(property);
        const auto* targetValue = ptr.Get(target);
        EXPECT_EQ(targetValue, nullptr) << property;
    }
}
void Epa4AllTransformerTest::checkMappedValues(const rapidjson::Value& target, const std::vector<MappedValue>& mappings)
{
    for (const auto& mapping : mappings)
    {
        const auto ptr = makePointer(mapping.property);
        const auto* targetValue = ptr.Get(target);
        ASSERT_TRUE(targetValue || mapping.canBeMissing) << mapping.property;
        if (targetValue)
        {
            ASSERT_TRUE(targetValue->IsString()) << mapping.property;
            EXPECT_EQ(mapping.targetValue, str(*targetValue)) << mapping.property;
        }
    }
    if (auto* profile = rapidjson::Pointer{"/meta/profile/0"}.Get(target))
    {
        const std::string_view profileStr = profile->GetString();
        EXPECT_EQ(profileStr.find('|'), std::string_view::npos) << profileStr;
    }
}

void Epa4AllTransformerTest::checkCopiedValues(const rapidjson::Value& source, const rapidjson::Value& target,
                                               const std::vector<CopiedValue>& mappings)
{
    for (const auto& mapping : mappings)
    {
        const auto sourcePointer = makePointer(mapping.sourceProperty);
        const auto* sourceValue = sourcePointer.Get(source);
        if (sourceValue)
        {
            const auto targetPointer = makePointer(mapping.targetProperty);
            const auto* targetValue = targetPointer.Get(target);
            ASSERT_TRUE(targetValue) << mapping.targetProperty;
            EXPECT_EQ(str(*sourceValue), str(*targetValue)) << mapping.sourceProperty;
        }
    }
}

void Epa4AllTransformerTest::checkExtensions(const rapidjson::Value& source, const rapidjson::Value& target,
                                             std::vector<ExtensionMapping>& mappings)
{
    static const rapidjson::Pointer extensionArrayPtr("/extension");
    const auto* extensionArray = extensionArrayPtr.Get(target);
    if (extensionArray)
    {
        for (const auto& extension : extensionArray->GetArray())
        {
            static const rapidjson::Pointer urlPointer("/url");
            const auto* url = urlPointer.Get(extension);
            bool foundMapping = false;
            for (auto& mapping : mappings)
            {
                if (mapping.targetUrl == str(*url))
                {
                    foundMapping = true;
                    if (! mapping.sourceUrl.empty())
                    {
                        const auto* sourceExtension = findExtension(source, mapping.sourceUrl);
                        ASSERT_NE(sourceExtension, nullptr)
                            << "Extension not found in source, mapping definition in test must be wrong: " << mapping.sourceUrl;
                        checkRetainedProperties(*sourceExtension, extension, mapping.retainedValues);
                    }
                    checkPropertiesNotInTarget(extension, mapping.emptyInTarget);
                    checkMappedValues(extension, mapping.mappedValues);
                    mapping.found = true;
                }
            }
            EXPECT_TRUE(foundMapping) << "Found extension not allowed in target: " << str(*url);
        }
    }

    const fhirtools::DefinitionKey def{"https://gematik.de/fhir/epa-medication/StructureDefinition/epa-op-provide-prescription-erp-input-parameters"};
    auto epaVer = getRepo(def, model::Timestamp::now())->findStructure(def)->version();
    for (auto& mapping : mappings)
    {
        if (mapping.sinceVersion <= epaVer)
        {
            EXPECT_EQ(mapping.found, mapping.sourceUrl.empty() || findExtension(source, mapping.sourceUrl) != nullptr)
                << "extension not found in target: " << mapping.targetUrl;
        }
    }
}
void Epa4AllTransformerTest::checkExtensionRemoved(const rapidjson::Value& source, const rapidjson::Value& target,
                                                   const std::string& extensionUrl, bool forceSource)
{
    if (forceSource)
    {
        auto sourceResource = model::UnspecifiedResource::fromJson(source);
        auto sourceExtension = sourceResource.getExtension(extensionUrl);
        ASSERT_TRUE(sourceExtension.has_value());
    }
    auto targetResource = model::UnspecifiedResource::fromJson(target);
    auto targetExtension = targetResource.getExtension(extensionUrl);
    ASSERT_FALSE(targetExtension.has_value());
}
void Epa4AllTransformerTest::checkIdentifier(const rapidjson::Value& resource, const std::string_view& expectedSystem,
                                             const std::string_view& expectedValue,
                                             std::optional<size_t> expectedEntries)
{
    const auto* identifiers = rapidjson::Pointer{"/identifier"}.Get(resource);
    ASSERT_TRUE(identifiers && identifiers->IsArray());
    if (expectedEntries.has_value())
    {
        EXPECT_EQ(identifiers->GetArray().Size(), expectedEntries.value());
    }
    bool found = false;
    for (const auto& identifier : identifiers->GetArray())
    {
        const auto* system = rapidjson::Pointer{"/system"}.Get(identifier);
        ASSERT_TRUE(system && system->IsString());
        if (model::NumberAsStringParserDocument::getStringValueFromValue(system) == expectedSystem)
        {
            found = true;
            const auto* value = rapidjson::Pointer{"/value"}.Get(identifier);
            ASSERT_TRUE(value && value->IsString());
            EXPECT_EQ(model::NumberAsStringParserDocument::getStringValueFromValue(value), expectedValue);
            break;
        }
    }
    EXPECT_TRUE(found) << "Telematik-ID not found in Organization.identifiers array";
}
void Epa4AllTransformerTest::checkMedicationIngredientArray(const rapidjson::Value& source,
                                                            const rapidjson::Value& target, bool checkTransformedPzn)
{
    static const rapidjson::Pointer ingredientArrayPtr{"/ingredient"};
    const auto* sourceIngredientArray = ingredientArrayPtr.Get(source);
    const auto* targetIngredientArray = ingredientArrayPtr.Get(target);
    ASSERT_EQ(sourceIngredientArray != nullptr, targetIngredientArray != nullptr);
    if (sourceIngredientArray)
    {
        ASSERT_EQ(sourceIngredientArray->GetArray().Size(), targetIngredientArray->GetArray().Size());
        for (unsigned int i = 0; i < sourceIngredientArray->GetArray().Size(); ++i)
        {
            const auto& sourceIngredientItem = sourceIngredientArray->GetArray()[i];
            const auto& targetIngredientItem = targetIngredientArray->GetArray()[i];
            static const rapidjson::Pointer textPtr{"/itemCodeableConcept/text"};
            const auto sourceText =
                model::NumberAsStringParserDocument::getOptionalStringValue(sourceIngredientItem, textPtr);
            static const rapidjson::Pointer codingArrayPtr{"/itemCodeableConcept/coding"};
            const auto* sourceCodingArray = codingArrayPtr.Get(sourceIngredientItem);
            if (sourceCodingArray)
            {
                for (const auto& sourceCodingItem : sourceCodingArray->GetArray())
                {
                    static const rapidjson::Pointer systemPtr{"/system"};
                    static const rapidjson::Pointer codePtr{"/code"};
                    const auto system =
                        model::NumberAsStringParserDocument::getOptionalStringValue(sourceCodingItem, systemPtr);
                    ASSERT_TRUE(system);
                    const auto* targetCodingArray = codingArrayPtr.Get(targetIngredientItem);
                    if (system != "http://fhir.de/CodeSystem/ifa/pzn")
                    {
                        ASSERT_TRUE(targetCodingArray);
                        const auto targetText =
                            model::NumberAsStringParserDocument::getOptionalStringValue(targetIngredientItem, textPtr);
                        EXPECT_EQ(sourceText, targetText);
                        const auto* targetCodingItem = model::NumberAsStringParserDocument::findMemberInArray(
                            targetCodingArray, systemPtr, *system);
                        ASSERT_TRUE(targetCodingItem);
                        const auto targetCode =
                            model::NumberAsStringParserDocument::getOptionalStringValue(*targetCodingItem, codePtr);
                        const auto sourceCode =
                            model::NumberAsStringParserDocument::getOptionalStringValue(sourceCodingItem, codePtr);
                        EXPECT_EQ(targetCode, sourceCode) << *system;
                    }
                    else
                    {
                        if (targetCodingArray)
                        {
                            EXPECT_FALSE(model::NumberAsStringParserDocument::findMemberInArray(targetCodingArray,
                                                                                                systemPtr, *system));
                        }
                        if (checkTransformedPzn)
                        {
                            static const rapidjson::Pointer itemReferencePtr{"/itemReference/reference"};
                            const auto itemReference = model::NumberAsStringParserDocument::getOptionalStringValue(
                                targetIngredientItem, itemReferencePtr);
                            ASSERT_TRUE(itemReference);
                            checkExpression(
                                (std::stringstream{} << "ingredient[" << i << "].itemReference.reference.resolve()")
                                    .str(),
                                fhirtools::DefinitionKey{
                                    "https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication|1.0"},
                                &target);
                        }
                    }
                }
            }
        }
    }
}
void Epa4AllTransformerTest::checkMedicationContainedArray(const rapidjson::Value& source,
                                                           const rapidjson::Value& target)
{
    static const rapidjson::Pointer ingredientArrayPtr{"/ingredient"};
    const auto* sourceIngredientArray = ingredientArrayPtr.Get(source);
    const auto* targetIngredientArray = ingredientArrayPtr.Get(target);
    ASSERT_EQ(sourceIngredientArray != nullptr, targetIngredientArray != nullptr);
    if (sourceIngredientArray)
    {
        ASSERT_EQ(sourceIngredientArray->GetArray().Size(), targetIngredientArray->GetArray().Size());
        for (unsigned int i = 0; i < sourceIngredientArray->GetArray().Size(); ++i)
        {
            const auto& sourceIngredientItem = sourceIngredientArray->GetArray()[i];
            static const rapidjson::Pointer textPtr{"/itemCodeableConcept/text"};
            static const rapidjson::Pointer codingArrayPtr{"/itemCodeableConcept/coding"};
            const auto* sourceCodingArray = codingArrayPtr.Get(sourceIngredientItem);
            if (sourceCodingArray)
            {
                for (const auto& sourceCodingItem : sourceCodingArray->GetArray())
                {
                    static const rapidjson::Pointer systemPtr{"/system"};
                    static const rapidjson::Pointer codePtr{"/code"};
                    const auto system =
                        model::NumberAsStringParserDocument::getOptionalStringValue(sourceCodingItem, systemPtr);
                    ASSERT_TRUE(system);
                    const auto sourceCode =
                        model::NumberAsStringParserDocument::getOptionalStringValue(sourceCodingItem, codePtr);
                    if (system == "http://fhir.de/CodeSystem/ifa/pzn")
                    {
                        const rapidjson::Pointer containedArrayPtr{"/contained"};
                        const auto* targetContainedArray = containedArrayPtr.Get(target);
                        EXPECT_TRUE(targetContainedArray);
                        if (targetContainedArray)
                        {
                            int matchingCount = 0;
                            for (const auto& targetContainedItem : targetContainedArray->GetArray())
                            {
                                const rapidjson::Pointer extensionPtr{"/extension"};
                                const auto* targetExtensionArray = extensionPtr.Get(targetContainedItem);
                                ASSERT_TRUE(targetExtensionArray);
                                EXPECT_TRUE(targetExtensionArray->IsArray());
                                const rapidjson::Pointer codeCodingPtr{"/code/coding"};
                                const auto* targetCodeCodingArray = codeCodingPtr.Get(targetContainedItem);
                                ASSERT_TRUE(targetCodeCodingArray);
                                const auto* targetCodingItem = model::NumberAsStringParserDocument::findMemberInArray(
                                    targetCodeCodingArray, rapidjson::Pointer{"/code"}, *sourceCode);
                                if (targetCodingItem)
                                {
                                    ++matchingCount;
                                }
                            }
                            EXPECT_EQ(matchingCount, 1);
                        }
                    }
                }
            }
        }
    }
}
void Epa4AllTransformerTest::checkMedicationCodingArray(const rapidjson::Value& source, const rapidjson::Value& target)
{
    F_015.test("Beim Mapping von Medication.code.coding müssen alle Codings entfernt werden welche nicht explizit "
               "unter coding im EPA Medication Profil profiliert sind");
    static const std::unordered_set<std::string_view> allowList{
        model::resource::code_system::pzn, model::resource::code_system::atc, model::resource::code_system::ask,
        model::resource::code_system::sct};
    static const rapidjson::Pointer codingArrayPtr{"/code/coding"};
    static const rapidjson::Pointer systemPtr{"/system"};
    const auto* sourceArray = codingArrayPtr.Get(source);
    const auto* targetArray = codingArrayPtr.Get(target);
    for (const auto& item : sourceArray->GetArray())
    {
        const auto system = model::NumberAsStringParserDocument::getOptionalStringValue(item, systemPtr);
        const auto* targetItem =
            model::NumberAsStringParserDocument::findMemberInArray(targetArray, systemPtr, *system);
        if (allowList.contains(*system))
        {
            ASSERT_TRUE(targetItem);
            EXPECT_EQ(serialize(item), serialize(*targetItem));
        }
        else
        {
            EXPECT_FALSE(targetItem);
        }
    }
}

void Epa4AllTransformerTest::checkContainedMedicationTypeExtensions(const rapidjson::Value& epaMedication,
                                                                    const std::string& expectedValue)
{
    static const rapidjson::Pointer containedArrayPtr{"/contained"};
    const auto* containedArray = containedArrayPtr.Get(epaMedication);
    ASSERT_TRUE(containedArray);
    for (const auto& contained : containedArray->GetArray())
    {
        expectEpaMedicationTypeExtension(contained, expectedValue);
    }
}

void Epa4AllTransformerTest::expectEpaMedicationTypeExtension(const rapidjson::Value& epaMedication,
                                                              const std::string& expectedValue)
{
    static const rapidjson::Pointer extensionArrayPtr{"/extension"};
    bool found = false;
    std::string foundOther;
    bool const expectNoTypeExtension = expectedValue.empty();

    const auto* extensionArray = extensionArrayPtr.Get(epaMedication);
    ASSERT_TRUE(extensionArray);
    for (const auto& extension : extensionArray->GetArray())
    {
        static const rapidjson::Pointer urlPointer{"/url"};
        const auto* url = urlPointer.Get(extension);
        ASSERT_TRUE(url);
        if (str(*url) == "https://gematik.de/fhir/epa-medication/StructureDefinition/epa-medication-type-extension")
        {
            static const rapidjson::Pointer valuePointer{"/valueCoding/code"};
            const auto* value = valuePointer.Get(extension);
            ASSERT_TRUE(value);
            if (str(*value) == expectedValue)
            {
                found = true;
            }
            else
            {
                foundOther = str(*value);
            }
        }
    }

    EXPECT_TRUE(found || expectNoTypeExtension)
        << "did not find expected epa-medication-type-extension: " << expectedValue << ": " << serialize(epaMedication);
    EXPECT_TRUE(foundOther.empty()) << "found epa-medication-type-extension of wrong type: " << foundOther << ": "
                                    << serialize(epaMedication);
}

rapidjson::Pointer Epa4AllTransformerTest::makePointer(std::string_view property)
{
    std::string p{property};
    // Property format: ResourceName.property.subproperty
    // strip ResourceName.
    p = p.substr(p.find_first_of('.'));// keep the '.'
    std::ranges::replace(p, '.', '/');
    if (! p.starts_with('/'))
    {
        p = "/" + p;
    }
    return rapidjson::Pointer{p};
}
std::string Epa4AllTransformerTest::serialize(const rapidjson::Value& value)
{
    rapidjson::StringBuffer buffer;
    model::NumberAsStringParserWriter<rapidjson::StringBuffer> writer(buffer);
    value.Accept(writer);
    return {buffer.GetString()};
}
const rapidjson::Value* Epa4AllTransformerTest::findExtension(const rapidjson::Value& where, const std::string& url)
{
    static const rapidjson::Pointer extensionPtr("/extension");
    static const rapidjson::Pointer urlPtr("/url");
    const auto* array = extensionPtr.Get(where);
    return model::NumberAsStringParserDocument::findMemberInArray(array, urlPtr, url);
}
std::string Epa4AllTransformerTest::str(const rapidjson::Value& value)
{
    const auto strOpt = model::NumberAsStringParserDocument::getStringValueFromValue(&value);
    return std::string{strOpt};
}
void Epa4AllTransformerTest::validate(fhirtools::DefinitionKey targetProfileKey, const rapidjson::Value* resource,
                                      const model::Timestamp& timestamp)
{
    auto repoView = getRepo(targetProfileKey, timestamp);
    auto erpElement = createErpElement(targetProfileKey, resource, timestamp);
    auto validationResult = fhirtools::FhirPathValidator::validateWithProfiles(
        repoView, erpElement, erpElement->definitionPointer().element()->name(), {targetProfileKey}, {});
    EXPECT_LT(validationResult.highestSeverity(), fhirtools::Severity::error);
    if (validationResult.highestSeverity() > fhirtools::Severity::warning)
    {
        validationResult.dumpToLog();
    }
}
void Epa4AllTransformerTest::checkExpression(const std::string& expression, fhirtools::DefinitionKey targetProfileKey,
                                             const rapidjson::Value* resource)
{
    auto erpElement = createErpElement(targetProfileKey, resource, model::Timestamp::now());
    auto repoView = getRepo(targetProfileKey, model::Timestamp::now());
    auto parsedExpression = fhirtools::FhirPathParser::parse(std::addressof(Fhir::instance().backend()), expression);
    Expect3(parsedExpression, "could not parse " + expression, std::logic_error);
    auto resultCollection = parsedExpression->eval(fhirtools::EvaluationContext{repoView, erpElement}).collection;
    ASSERT_EQ(resultCollection.size(), 1) << expression << " did not evaluate";
    EXPECT_TRUE(resultCollection.boolean()->asBool());
}
std::shared_ptr<ErpElement> Epa4AllTransformerTest::createErpElement(fhirtools::DefinitionKey targetProfileKey,
                                                                     const rapidjson::Value* resource,
                                                                     const model::Timestamp& timestamp)
{
    auto repoView = getRepo(targetProfileKey, timestamp);
    const auto* targetProfile = repoView->findStructure(targetProfileKey);
    Expect(targetProfile, "profile not found in repo view " + to_string(targetProfileKey));
    auto erpElement = std::make_shared<ErpElement>(
        std::addressof(Fhir::instance().backend()), std::weak_ptr<const fhirtools::Element>{},
        fhirtools::ProfiledElementTypeInfo{*targetProfile}, resource, nullptr);
    return erpElement;
}
std::shared_ptr<const fhirtools::FhirStructureRepositoryView>
Epa4AllTransformerTest::getRepo(fhirtools::DefinitionKey targetProfileKey, const model::Timestamp& timestamp)
{
    auto viewList = Fhir::instance().structureRepository(timestamp);
    auto repoView = viewList.match(targetProfileKey);
    Expect(repoView, "No repository view found for " + to_string(targetProfileKey));
    std::cout << "key: " << targetProfileKey << " view: " << repoView->id() << std::endl;
    return repoView;
}

struct Versions {
    ResourceTemplates::Versions::KBV_ERP kbvVersion;
    ResourceTemplates::Versions::GEM_ERP gemVersion;
};
class Epa4AllTransformerTestP : public Epa4AllTransformerTest, public testing::WithParamInterface<Versions>
{
public:
    static std::string name(testing::TestParamInfo<ParamType> p)
    {
        return String::replaceAll(
            "KBV" + p.param.kbvVersion.version().value() + "__GEM" + p.param.gemVersion.version().value(), ".", "_");
    }
};

TEST_P(Epa4AllTransformerTestP, transformPrescriptionMedicationRequestTest)
{
    auto kbvBundleXml = ResourceTemplates::kbvBundleMvoXml({.kbvVersion = GetParam().kbvVersion});
    LOG(INFO) << "Bundle: \n" << kbvBundleXml;
    auto kbvBundle = model::Bundle::fromXmlNoValidation(kbvBundleXml);
    auto kbvMedicationRequest = kbvBundle.getUniqueResourceByType<model::KbvMedicationRequest>();

    std::optional<model::EPAOpProvidePrescriptionERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformPrescription(
                        kbvBundle, telematikIdFromQes, telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));
    ASSERT_TRUE(params);
    std::cout << params->serializeToJsonString() << std::endl;
    EXPECT_EQ(params->getPrescriptionId(), kbvBundle.getIdentifier());

    F_001.test("Parameters.authoredOn wird aus MedicationRequest.authoredOn übernommen");
    EXPECT_EQ(params->getAuthoredOn(), kbvMedicationRequest.authoredOn());

    const auto* medicationRequest = params->getMedicationRequest();
    ASSERT_NE(medicationRequest, nullptr);

    checkMedicationRequest(kbvMedicationRequest.jsonDocument(), *medicationRequest,
                           kbvBundle.getUniqueResourceByType<model::Patient>().kvnr());
}

TEST_P(Epa4AllTransformerTestP, transformPrescriptionMedicationMvoTest)
{
    F_021.test("Test for presence of all expected properties");
    // test that the transformer adds code and system, since these are missing in v 1.3.
    auto kbvBundleXml = ResourceTemplates::kbvBundleMvoXml({.kbvVersion = GetParam().kbvVersion});
    auto kbvBundle = model::Bundle::fromXmlNoValidation(kbvBundleXml);
    auto kbvMedication = kbvBundle.getUniqueResourceByType<model::KbvMedicationGeneric>();

    std::optional<model::EPAOpProvidePrescriptionERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformPrescription(
                        kbvBundle, telematikIdFromQes, telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));
    ASSERT_TRUE(params);

    const auto* medication = params->getMedication();
    ASSERT_TRUE(medication);
    checkMedicationPzn(kbvMedication.jsonDocument(), *medication);
}

TEST_P(Epa4AllTransformerTestP, transformPrescriptionMedicationPZNTest)
{
    auto kbvBundleXml = ResourceTemplates::kbvBundleXml({
        .kbvVersion = GetParam().kbvVersion,
        .medicationOptions =
            {
                .version = GetParam().kbvVersion,
                .templatePrefix = ResourceTemplates::MedicationOptions::PZN,
            },
    });
    auto kbvBundle = model::Bundle::fromXmlNoValidation(kbvBundleXml);
    auto kbvMedication = kbvBundle.getUniqueResourceByType<model::KbvMedicationGeneric>();

    std::optional<model::EPAOpProvidePrescriptionERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformPrescription(
                        kbvBundle, telematikIdFromQes, telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));
    ASSERT_TRUE(params);

    const auto* medication = params->getMedication();
    ASSERT_TRUE(medication);
    checkMedicationPzn(kbvMedication.jsonDocument(), *medication);
}

TEST_P(Epa4AllTransformerTestP, transformPrescriptionMedicationCompoundingTest)
{
    auto kbvBundleXml = ResourceTemplates::kbvBundleXml({
        .kbvVersion = GetParam().kbvVersion,
        .medicationOptions =
            {
                .version = GetParam().kbvVersion,
                .templatePrefix = ResourceTemplates::MedicationOptions::COMPOUNDING,
            },
    });
    auto kbvBundle = model::Bundle::fromXmlNoValidation(kbvBundleXml);
    auto kbvMedication = kbvBundle.getUniqueResourceByType<model::KbvMedicationGeneric>();

    std::optional<model::EPAOpProvidePrescriptionERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformPrescription(
                        kbvBundle, telematikIdFromQes, telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));
    ASSERT_TRUE(params);

    const auto* medication = params->getMedication();
    ASSERT_TRUE(medication);
    checkMedicationCompounding(kbvMedication.jsonDocument(), *medication);
}

TEST_P(Epa4AllTransformerTestP, transformPrescriptionMedicationFreeTextTest)
{
    auto kbvBundleXml = ResourceTemplates::kbvBundleXml({
        .kbvVersion = GetParam().kbvVersion,
        .medicationOptions =
            {
                .version = GetParam().kbvVersion,
                .templatePrefix = ResourceTemplates::MedicationOptions::FREETEXT,
            },
    });
    auto kbvBundle = model::Bundle::fromXmlNoValidation(kbvBundleXml);
    auto kbvMedication = kbvBundle.getUniqueResourceByType<model::KbvMedicationGeneric>();

    std::optional<model::EPAOpProvidePrescriptionERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformPrescription(
                        kbvBundle, telematikIdFromQes, telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));
    ASSERT_TRUE(params);

    const auto* medication = params->getMedication();
    ASSERT_TRUE(medication);
    checkMedicationFreeText(kbvMedication.jsonDocument(), *medication);
}


TEST_P(Epa4AllTransformerTestP, transformPrescriptionMedicationIngredientTest)
{
    auto kbvBundleXml = ResourceTemplates::kbvBundleXml({
        .kbvVersion = GetParam().kbvVersion,
        .medicationOptions =
            {
                .version = GetParam().kbvVersion,
                .templatePrefix = ResourceTemplates::MedicationOptions::INGREDIENT,
            },
    });
    auto kbvBundle = model::Bundle::fromXmlNoValidation(kbvBundleXml);
    auto kbvMedication = kbvBundle.getUniqueResourceByType<model::KbvMedicationGeneric>();

    std::optional<model::EPAOpProvidePrescriptionERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformPrescription(
                        kbvBundle, telematikIdFromQes, telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));
    ASSERT_TRUE(params);

    std::cout << params->serializeToJsonString() << std::endl;

    const auto* medication = params->getMedication();
    ASSERT_TRUE(medication);
    checkMedicationIngredient(kbvMedication.jsonDocument(), *medication);
    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/"
                                      "epa-op-provide-prescription-erp-input-parameters"},
             &params->jsonDocument());

    F_002.test("Regel für Referenzen");
    F_003.test("Umschreiben von Referenzen");
    checkExpression("parameter[0].part[2].resource.medicationReference.reference.resolve()",
                    fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/"
                                             "epa-op-provide-prescription-erp-input-parameters"},
                    &params->jsonDocument());
}

TEST_P(Epa4AllTransformerTestP, transformPrescriptionOrganizationTest)
{
    auto kbvBundleXml = ResourceTemplates::kbvBundleXml({.kbvVersion = GetParam().kbvVersion});
    auto kbvBundle = model::Bundle::fromXmlNoValidation(kbvBundleXml);
    auto kbvOrganization = kbvBundle.getUniqueResourceByType<model::KbvOrganization>();

    std::optional<model::EPAOpProvidePrescriptionERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformPrescription(
                        kbvBundle, telematikIdFromQes, telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));
    ASSERT_TRUE(params);

    const auto* organization = params->getOrganization();
    ASSERT_TRUE(organization);
    std::cout << serialize(*organization) << std::endl;

    checkOrganization(kbvOrganization.jsonDocument(), *organization);
}

TEST_P(Epa4AllTransformerTestP, transformPrescriptionPractitionerTest)
{
    auto kbvBundleXml = ResourceTemplates::kbvBundleXml({.kbvVersion = GetParam().kbvVersion});
    auto kbvBundle = model::Bundle::fromXmlNoValidation(kbvBundleXml);
    auto kbvPractitioner = kbvBundle.getUniqueResourceByType<model::KbvPractitioner>();


    std::cout << kbvPractitioner.serializeToJsonString() << std::endl;

    std::optional<model::EPAOpProvidePrescriptionERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformPrescription(
                        kbvBundle, telematikIdFromQes, telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));
    ASSERT_TRUE(params);

    std::cout << params->serializeToJsonString() << std::endl;

    const auto* practitioner = params->getPractitioner();
    ASSERT_TRUE(practitioner);

    checkPractitioner(kbvPractitioner.jsonDocument(), *practitioner);
    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/"
                                      "epa-op-provide-prescription-erp-input-parameters"},
             &params->jsonDocument());
    checkMappedValues(*practitioner, {MappedValue{.property = "Practitioner.name.0.text",
                                                  .targetValue = "AC Dr. med. Hans Topp-Glücklich"}});
}

TEST_P(Epa4AllTransformerTestP, transformPrescriptionTwoPractitionersTest)
{
    F_016.test("Beim Mapping für provide-prescription muss der Practitioner übernommen werden, welcher in der "
               "Composition unter “author” referenziert wird");
    auto kbvBundleXml =
        ResourceTemplates::kbvBundleXml({.kbvVersion = GetParam().kbvVersion,
                                         .medicationOptions = {
                                             .version = GetParam().kbvVersion,
                                             .templatePrefix = ResourceTemplates::MedicationOptions::INGREDIENT,
                                         }});
    auto kbvBundle = model::Bundle::fromXmlNoValidation(kbvBundleXml);

    using namespace std::string_literals;
    model::KbvPractitioner additionalPractioner = model::KbvPractitioner::fromXmlNoValidation(
        ResourceTemplates::kbvPractitionerXml({.id = "number-2", .telematikId = "number-2", .givenName = "Number 2"}));
    kbvBundle.addResource("http://pvs.praxis.local/fhir/Practitioner/"s.append(*additionalPractioner.getId()), {}, {},
                          additionalPractioner.jsonDocument());
    const rapidjson::Pointer authorPointer("/entry/0/resource/author/0/reference");
    kbvBundle.setValue(authorPointer, "Practitioner/"s.append(*additionalPractioner.getId()));

    std::cout << kbvBundle.serializeToJsonString() << std::endl;
    auto kbvPractitioners = kbvBundle.getResourcesByType<model::KbvPractitioner>();
    ASSERT_EQ(kbvPractitioners.size(), 2);

    std::optional<model::EPAOpProvidePrescriptionERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformPrescription(
                        kbvBundle, telematikIdFromQes, telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));
    ASSERT_TRUE(params);

    const auto* practitioner = params->getPractitioner();
    ASSERT_TRUE(practitioner);

    checkPractitioner(additionalPractioner.jsonDocument(), *practitioner);
    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/"
                                      "epa-op-provide-prescription-erp-input-parameters"},
             &params->jsonDocument());
    checkMappedValues(*practitioner, {MappedValue{.property = "Practitioner.name.0.text",
                                                  .targetValue = "AC Dr. med. Number 2 Topp-Glücklich"}});
}

TEST_F(Epa4AllTransformerTest, buildPractitionerName)
{
    F_011.test("Der Practitioner.name.text ist ein Pflichtfeld und muss aus den Namensinformationen erzeugt werden");
    const std::string nameJson =
        R"_({"use": "official", "_family": {"extension": [{"url": "http://fhir.de/StructureDefinition/humanname-namenszusatz", "valueString": "von"}, {"url": "http://hl7.org/fhir/StructureDefinition/humanname-own-name", "valueString": "Müller"}, {"url": "http://hl7.org/fhir/StructureDefinition/humanname-own-prefix", "valueString": "Dr."}]}, "family": "Müller", "given": ["Hans"], "_prefix": [{"extension": [{"url": "http://hl7.org/fhir/StructureDefinition/iso21090-EN-qualifier", "valueCode": "AC"}]}], "prefix": ["Prof."]})_";
    auto doc = model::NumberAsStringParserDocument::fromJson(nameJson);
    const auto name = Epa4AllTransformer::buildPractitionerName(doc);
    EXPECT_EQ(name, "AC Prof. Hans Dr. Müller von");
}

TEST_P(Epa4AllTransformerTestP, transformMedicationDispense)
{
    ResourceTemplates::MedicationDispenseBundleOptions options{
        .gematikVersion = GetParam().gemVersion,
        .medicationDispenses = {ResourceTemplates::MedicationDispenseOptions{
                                    .whenHandedOver = model::Timestamp::now().toGermanDate(),
                                    .gematikVersion = GetParam().gemVersion,
                                    .medication =
                                        ResourceTemplates::MedicationOptions{.version = GetParam().gemVersion}},
                                ResourceTemplates::MedicationDispenseOptions{
                                    .whenHandedOver = model::Timestamp::now().toGermanDate(),
                                    .gematikVersion = GetParam().gemVersion,
                                    .medication =
                                        ResourceTemplates::MedicationOptions{.version = GetParam().gemVersion}}},
        .prescriptionId = model::PrescriptionId::fromString("160.123.456.789.123.58")};
    auto medicationDispenseBundle1 = ResourceTemplates::internal_type::medicationDispenseBundle(options);
    auto medicationDispenseBundle =
        model::Bundle::fromXmlNoValidation(medicationDispenseBundle1.serializeToXmlString());

    if (GetParam().gemVersion < ResourceTemplates::Versions::GEM_ERP_1_6_2)
    {
        // not allowed in 1.6
        const rapidjson::Pointer patientInstructionPointer("/entry/3/resource/dosageInstruction/0/patientInstruction");
        medicationDispenseBundle.setValue(patientInstructionPointer, "Patientenanweisung");
    }

    std::optional<model::EPAOpProvideDispensationERPInputParameters> params;
    ASSERT_NO_THROW(params = Epa4AllTransformer::transformMedicationDispense(
                        medicationDispenseBundle, options.prescriptionId, model::Timestamp::now(),
                        telematikIdFromAccessToken, organizationNameFromJwt,
                        std::string{profession_oid::oid_oeffentliche_apotheke}));

    std::cout << medicationDispenseBundle.serializeToJsonString() << std::endl;
    std::cout << params->jsonDocument().serializeToJsonString() << std::endl;

    EXPECT_EQ(params->getMedications().size(), options.medicationDispenses.size());
    EXPECT_EQ(params->getMedicationDispenses().size(), options.medicationDispenses.size());

    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/"
                                      "epa-op-provide-dispensation-erp-input-parameters"},
             &params->jsonDocument());
    checkExpression("parameter[0].part[3].resource.medicationReference.reference.resolve()",
                    fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/"
                                             "epa-op-provide-prescription-erp-input-parameters"},
                    &params->jsonDocument());

    auto dispenses = params->getMedicationDispenses();
    ASSERT_EQ(dispenses.size(), 2);
    checkPropertiesNotInTarget(*dispenses[1], {"MedicationDispense.dosageInstruction.0.patientInstruction"});
    if (GetParam().gemVersion < ResourceTemplates::Versions::GEM_ERP_1_6_2)
    {
        checkMappedValues(*dispenses[1], {MappedValue{.property = "MedicationDispense.dosageInstruction.0.text",
                                                      .targetValue = "1-0-1-0; Patientenanweisung"}});
    }
}

INSTANTIATE_TEST_SUITE_P(Epa4AllTransformerTest, Epa4AllTransformerTestP,
                         testing::Values(Versions{.kbvVersion = ResourceTemplates::Versions::KBV_ERP_1_3_3,
                                                  .gemVersion = ResourceTemplates::Versions::GEM_ERP_1_5_2},
                                         Versions{.kbvVersion = ResourceTemplates::Versions::KBV_ERP_1_4_4,
                                                  .gemVersion = ResourceTemplates::Versions::GEM_ERP_1_6_2}),
                         &Epa4AllTransformerTestP::name);

TEST_F(Epa4AllTransformerTest, Erp38096AtcVersion)
{
    auto xml = ResourceManager::instance().getStringResource(
        "test/fhir/transformer/ibm_erp-38096-atc-version/close-input-param.xml");
    model::MedicationsAndDispenses medicationsAndDispenses;
    medicationsAndDispenses.addFromParameters(model::MedicationDispenseOperationParameters::fromXmlNoValidation(xml));
    model::MedicationDispenseBundle medicationDispenseBundle1{"", medicationsAndDispenses.medicationDispenses,
                                                              medicationsAndDispenses.medications};
    auto medicationDispenseBundle =
        model::Bundle::fromXmlNoValidation(medicationDispenseBundle1.serializeToXmlString());
    auto transformed = Epa4AllTransformer::transformMedicationDispense(
        medicationDispenseBundle, model::PrescriptionId::fromString("160.000.000.127.516.77"), model::Timestamp::now(),
        telematikIdFromAccessToken, organizationNameFromJwt, std::string{profession_oid::oid_oeffentliche_apotheke});
    std::cout << serialize(transformed.jsonDocument()) << std::endl;
    validate(fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/"
                                      "epa-op-provide-dispensation-erp-input-parameters|1.3"},
             &transformed.jsonDocument());
    checkExpression("parameter[0].part[4].resource.code.coding[0].version.exists()",
                    fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/"
                                             "epa-op-provide-prescription-erp-input-parameters"},
                    &transformed.jsonDocument());
    checkExpression("parameter[0].part[4].resource.ingredient[0].itemCodeableConcept.coding[0].version.exists()",
                    fhirtools::DefinitionKey{"https://gematik.de/fhir/epa-medication/StructureDefinition/"
                                             "epa-op-provide-prescription-erp-input-parameters"},
                    &transformed.jsonDocument());
}

namespace
{
struct ContainedMedicationAtcVersionParams
{
    std::string name;
    std::string codingPath;
    std::string existingVersion;
};

class Epa4AllTransformerContainedAtcVersionTest
    : public Epa4AllTransformerTest,
      public testing::WithParamInterface<ContainedMedicationAtcVersionParams>
{
};
}

TEST_P(Epa4AllTransformerContainedAtcVersionTest, Erp39728ContainedMedicationAtcVersion)
{
    const auto& xml = ResourceManager::instance().getStringResource(
        "test/fhir/transformer/ibm_erp-39728-atc-version/test-atc-1.xml");
    model::MedicationsAndDispenses medicationsAndDispenses;
    medicationsAndDispenses.addFromParameters(model::MedicationDispenseOperationParameters::fromXmlNoValidation(xml));
    ASSERT_EQ(medicationsAndDispenses.medicationDispenses.size(), 1);
    // The exporter receives the dispense ID assigned by the processing context, not the UUID from $close.
    medicationsAndDispenses.medicationDispenses.front().setId(
        model::MedicationDispenseId::fromString("160.000.277.274.106.75-1"));
    ASSERT_EQ(medicationsAndDispenses.medications.size(), 1);
    auto medication = model::UnspecifiedResource::fromJson(medicationsAndDispenses.medications.front().jsonDocument());
    for (size_t i = 0; i < 2; ++i)
    {
        const auto codingPath = "/contained/" + std::to_string(i) + GetParam().codingPath;
        medication.setValue(rapidjson::Pointer{codingPath + "/system"}, model::resource::code_system::atc);
        medication.setValue(rapidjson::Pointer{codingPath + "/code"}, "R01AC03");
        if (! GetParam().existingVersion.empty())
        {
            medication.setValue(rapidjson::Pointer{codingPath + "/version"}, GetParam().existingVersion);
        }
    }
    medicationsAndDispenses.medications.front() = model::GemErpPrMedication::fromJson(medication.jsonDocument());
    model::MedicationDispenseBundle medicationDispenseBundle{"", medicationsAndDispenses.medicationDispenses,
                                                             medicationsAndDispenses.medications};
    auto bundle = model::Bundle::fromXmlNoValidation(medicationDispenseBundle.serializeToXmlString());
    auto transformed = Epa4AllTransformer::transformMedicationDispense(
        bundle, model::PrescriptionId::fromString("160.000.277.274.106.75"),
        model::Timestamp::fromFhirDateTime("2026-08-07"), telematikIdFromAccessToken, organizationNameFromJwt,
        std::string{profession_oid::oid_oeffentliche_apotheke});

    const auto medications = transformed.getMedications();
    ASSERT_EQ(medications.size(), 1);
    const auto* contained = rapidjson::Pointer{"/contained"}.Get(*medications.front());
    ASSERT_NE(contained, nullptr);
    ASSERT_TRUE(contained->IsArray());
    ASSERT_EQ(contained->Size(), 2);
    for (const auto& containedMedication : contained->GetArray())
    {
        SCOPED_TRACE(serialize(containedMedication));
        const auto* coding = rapidjson::Pointer{GetParam().codingPath}.Get(containedMedication);
        ASSERT_NE(coding, nullptr);
        const auto* system = rapidjson::Pointer{"/system"}.Get(*coding);
        ASSERT_NE(system, nullptr);
        ASSERT_EQ(str(*system), model::resource::code_system::atc);
        const auto* version = rapidjson::Pointer{"/version"}.Get(*coding);
        EXPECT_NE(version, nullptr);
        if (version)
        {
            EXPECT_EQ(str(*version), GetParam().existingVersion.empty() ? "2026" : GetParam().existingVersion);
        }
    }
}

INSTANTIATE_TEST_SUITE_P(
    Erp39728, Epa4AllTransformerContainedAtcVersionTest,
    testing::Values(
        ContainedMedicationAtcVersionParams{"IngredientMissingVersion", "/ingredient/0/itemCodeableConcept/coding/0", ""},
        ContainedMedicationAtcVersionParams{"IngredientExistingVersion", "/ingredient/0/itemCodeableConcept/coding/0", "2024"},
        ContainedMedicationAtcVersionParams{"CodeMissingVersion", "/code/coding/0", ""},
        ContainedMedicationAtcVersionParams{"CodeExistingVersion", "/code/coding/0", "2024"}),
    [](const testing::TestParamInfo<ContainedMedicationAtcVersionParams>& info) { return info.param.name; });
