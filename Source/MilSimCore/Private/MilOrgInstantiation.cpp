#include "MilOrgInstantiation.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationModel.h"
#include "MilUnitDefinition.h"
#include "MilSimLog.h"

namespace MilSim
{
	namespace
	{
		FMilOrgId InstantiateRecursive(const UMilOrgTemplate& Template, const FString& Name, FMilOrganizationModel& Model,
			FMilOrgId Parent, int32 Depth, int32 MaxDepth, FCreateUnitFunc CreateUnit, const FCreateVehicleFunc* CreateVehicle)
		{
			if (Depth > MaxDepth)
			{
				UE_LOG(LogMilSimOrg, Error, TEXT("Template %s: maximale Tiefe %d ueberschritten (zyklisches Template?)."), *Template.GetName(), MaxDepth);
				return FMilOrgId();
			}

			FMilOrgId OrgId;
			const EMilOrgResult Result = Model.AddOrg(Name, Template.Echelon, Parent, OrgId);
			if (Result != EMilOrgResult::Ok)
			{
				UE_LOG(LogMilSimOrg, Error, TEXT("Template %s: Organisation '%s' konnte nicht angelegt werden (%s)."), *Template.GetName(), *Name, LexToString(Result));
				return FMilOrgId();
			}
			Model.SetDoctrineRole(OrgId, Template.DoctrineRole); // E-M9
			Model.SetTemplateInfo(OrgId, Template.Branch, Template.ShortName); // I-M1

			for (const FMilOrgTemplateUnitSlot& Slot : Template.Units)
			{
				if (!Slot.Unit)
				{
					UE_LOG(LogMilSimOrg, Warning, TEXT("Template %s: Einheiten-Slot ohne Definition uebersprungen."), *Template.GetName());
					continue;
				}
				for (int32 Index = 0; Index < Slot.Count; ++Index)
				{
					const FMilUnitId UnitId = CreateUnit(*Slot.Unit, Slot.Role, OrgId);
					if (!UnitId.IsValid())
					{
						continue;
					}
					Model.AssignUnit(UnitId, OrgId);
					if (Slot.bIsCommander && Index == 0 && !Model.FindOrg(OrgId)->Commander.IsValid())
					{
						Model.SetCommander(OrgId, UnitId);
					}
				}
			}

			if (CreateVehicle)
			{
				for (const FMilOrgTemplateVehicleSlot& Slot : Template.Vehicles)
				{
					if (!Slot.Vehicle)
					{
						UE_LOG(LogMilSimOrg, Warning, TEXT("Template %s: Fahrzeug-Slot ohne Definition uebersprungen."), *Template.GetName());
						continue;
					}
					for (int32 Index = 0; Index < Slot.Count; ++Index)
					{
						const FMilVehicleId VehicleId = (*CreateVehicle)(*Slot.Vehicle, OrgId);
						if (VehicleId.IsValid())
						{
							Model.AssignVehicle(VehicleId, OrgId);
						}
					}
				}
			}

			for (const FMilOrgTemplateChild& Child : Template.Children)
			{
				if (!Child.Template)
				{
					UE_LOG(LogMilSimOrg, Warning, TEXT("Template %s: Unterverband ohne Template uebersprungen."), *Template.GetName());
					continue;
				}
				for (int32 Index = 0; Index < Child.Count; ++Index)
				{
					const FString ChildName = FString::Printf(TEXT("%d. %s"), Index + 1, *Child.Template->DisplayName.ToString());
					const FMilOrgId ChildId = InstantiateRecursive(*Child.Template, ChildName, Model, OrgId, Depth + 1, MaxDepth, CreateUnit, CreateVehicle);
					if (!ChildId.IsValid())
					{
						return FMilOrgId(); // Fehler nach oben weiterreichen; bereits angelegte Teile bleiben bestehen
					}
					if (Child.DoctrineRole.IsValid())
					{
						Model.SetDoctrineRole(ChildId, Child.DoctrineRole); // Rolle im Elternverband (I-M1)
					}
				}
			}
			return OrgId;
		}
	}

	int32 CountTemplateUnits(const UMilOrgTemplate& Template, int32 MaxDepth)
	{
		if (MaxDepth < 0)
		{
			return 0;
		}
		int32 Count = 0;
		for (const FMilOrgTemplateUnitSlot& Slot : Template.Units)
		{
			Count += Slot.Unit ? Slot.Count : 0;
		}
		for (const FMilOrgTemplateChild& Child : Template.Children)
		{
			if (Child.Template)
			{
				Count += Child.Count * CountTemplateUnits(*Child.Template, MaxDepth - 1);
			}
		}
		return Count;
	}

	FMilOrgId InstantiateOrgTemplate(const UMilOrgTemplate& Template, FMilOrganizationModel& Model,
		const FOrgInstantiationParams& Params, FCreateUnitFunc CreateUnit)
	{
		const FMilOrgId Root = InstantiateRecursive(Template, Template.DisplayName.ToString(), Model, Params.Parent, 0, Params.MaxDepth, CreateUnit, nullptr);
		if (Root.IsValid() && Params.Faction.IsValid())
		{
			Model.SetFaction(Root, Params.Faction);
		}
		return Root;
	}

	FMilOrgId InstantiateOrgTemplate(const UMilOrgTemplate& Template, FMilOrganizationModel& Model,
		const FOrgInstantiationParams& Params, FCreateUnitFunc CreateUnit, FCreateVehicleFunc CreateVehicle)
	{
		const FMilOrgId Root = InstantiateRecursive(Template, Template.DisplayName.ToString(), Model, Params.Parent, 0, Params.MaxDepth, CreateUnit, &CreateVehicle);
		if (Root.IsValid() && Params.Faction.IsValid())
		{
			Model.SetFaction(Root, Params.Faction);
		}
		return Root;
	}
}
