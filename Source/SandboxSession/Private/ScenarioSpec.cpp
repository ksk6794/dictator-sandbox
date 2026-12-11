#include "ScenarioSpec.h"

#include "SandboxJson.h"
#include "Misc/Paths.h"

/** A thing's "surface" (item 5 of the owner's list of 8 December 2026): what it gives is kept unless already set (the scenario's wins). */
static bool ReadPropSurface(const TSharedPtr<FJsonObject>& Json, const FString& Where, FScenarioProp& Out, FString& OutError)
{
	if (!Json.IsValid() || !Json->HasField(TEXT("surface")))
	{
		return true;
	}
	const TSharedPtr<FJsonObject>* Surface = nullptr;
	if (!Json->TryGetObjectField(TEXT("surface"), Surface) || !Surface || !(*Surface).IsValid())
	{
		OutError = FString::Printf(TEXT("%s: 'surface' is { \"friction\", \"restitution\", \"roll_resistance\" }"), *Where);
		return false;
	}
	const auto One = [&](const TCHAR* Name, TOptional<double>& Value, double Most)
	{
		double Number = 0.0;
		if (!(*Surface)->HasField(Name))
		{
			return true;
		}
		if (!(*Surface)->TryGetNumberField(Name, Number) || Number < 0.0 || Number > Most)
		{
			OutError = FString::Printf(TEXT("%s: surface.%s lies from 0 to %g"), *Where, Name, Most);
			return false;
		}
		if (!Value.IsSet())
		{
			Value = Number;
		}
		return true;
	};
	return One(TEXT("friction"), Out.Friction, 4.0) && One(TEXT("restitution"), Out.Restitution, 1.0) && One(TEXT("roll_resistance"), Out.RollResistance, 1.0);
}

/** A turned thing's spec, Specs/props/<Shape>.json: its profile from the knob's end, mass, handle and look (decision 495). */
static bool ReadPropShape(FScenarioProp& Out, bool bMassGiven, FString& OutError)
{
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Specs"), TEXT("props"), Out.Shape + TEXT(".json"));
	TSharedPtr<FJsonObject> Json;
	FString Error;
	if (!SandboxJson::LoadObject(Path, Json, Error))
	{
		OutError = FString::Printf(TEXT("the prop '%s': its shape '%s' cannot be read (%s)"), *Out.Name.ToString(), *Out.Shape, *Error);
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
	if (!Json->TryGetArrayField(TEXT("profile_cm"), Points) || Points->Num() < 2)
	{
		OutError = FString::Printf(TEXT("the shape '%s' needs 'profile_cm', two or more [distance from the knob, diameter] pairs"), *Path);
		return false;
	}
	TArray<FVector2D> FromKnob;
	for (const TSharedPtr<FJsonValue>& Value : *Points)
	{
		const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
		if (!Value.IsValid() || !Value->TryGetArray(Pair) || Pair->Num() != 2)
		{
			OutError = FString::Printf(TEXT("the shape '%s': every point of 'profile_cm' is [distance, diameter]"), *Path);
			return false;
		}
		const FVector2D Point((*Pair)[0]->AsNumber(), (*Pair)[1]->AsNumber() * 0.5);
		if (Point.Y < 0.1 || Point.Y > 50.0 || (FromKnob.Num() > 0 && Point.X <= FromKnob.Last().X))
		{
			OutError = FString::Printf(TEXT("the shape '%s': the distances grow and the diameters lie from 0.2 to 100 cm"), *Path);
			return false;
		}
		FromKnob.Add(Point);
	}
	// Its middle is the origin and the knob's end toward +x.
	const double Middle = 0.5 * (FromKnob[0].X + FromKnob.Last().X);
	for (const FVector2D& Point : FromKnob)
	{
		Out.ProfileCm.Add(FVector2D(Middle - Point.X, Point.Y));
	}
	double Number = 0.0;
	if (!bMassGiven)
	{
		if (!Json->TryGetNumberField(TEXT("mass_kg"), Out.MassKg))
		{
			OutError = FString::Printf(TEXT("the prop '%s' gives no 'mass_kg' and its shape '%s' none either"), *Out.Name.ToString(), *Path);
			return false;
		}
	}
	if (!Out.HandleCm.IsSet() && Json->TryGetNumberField(TEXT("handle_from_knob_cm"), Number))
	{
		Out.HandleCm = FVector(Middle - Number, 0.0, 0.0);
	}
	FVector Color;
	if (Json->HasField(TEXT("color")))
	{
		if (!SandboxJson::TryGetVector(Json, TEXT("color"), Color))
		{
			OutError = FString::Printf(TEXT("the shape '%s': 'color' is [r, g, b] from 0 to 1"), *Path);
			return false;
		}
		Out.Color = FLinearColor(Color.X, Color.Y, Color.Z);
	}
	if (Json->TryGetNumberField(TEXT("roughness"), Number))
	{
		Out.Roughness = Number;
	}
	return ReadPropSurface(Json, FString::Printf(TEXT("the shape '%s'"), *Path), Out, OutError);
}

/**
 * AQ-25: the body a scenario's "character" names, as the fields of "body" it stands for. A character is a manifest,
 * Specs/characters/<name>.json: "mesh", "physics_asset", "face", "clothes" and "grooms" (written by Tools/character-manifest.ps1);
 * or another character's manifest with fields of its own over it ({"character": "<name>", ...}: "default" is SandboxNPC70W on the
 * generated physics asset PA_SandboxNPC). The body's own "mesh", "physics_asset", "attached_meshes" and "attached_grooms" win
 * over the manifest's; "clothes": false and "grooms": false leave those out (a face filmed bare). False with a reason.
 */
static bool ResolveCharacter(const TSharedPtr<FJsonObject>& Body, TSharedPtr<FJsonObject>& OutBody, FString& OutCharacter, FString& OutError)
{
	if (!Body->HasField(TEXT("character")))
	{
		OutBody = Body;
		return true;
	}
	if (!Body->TryGetStringField(TEXT("character"), OutCharacter) || OutCharacter.IsEmpty())
	{
		OutError = TEXT("'body.character' must be the name of a manifest of Specs/characters");
		return false;
	}
	const auto Load = [&OutError](const FString& Name, TSharedPtr<FJsonObject>& Out)
	{
		const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Specs"), TEXT("characters"), Name + TEXT(".json"));
		if (!SandboxJson::LoadObject(Path, Out, OutError))
		{
			OutError = FString::Printf(TEXT("character '%s': %s (Tools\\character-manifest.ps1 -Name <character> writes one)"), *Name, *OutError);
			return false;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Out->Values)
		{
			static const TCHAR* const Known[] = { TEXT("about"), TEXT("character"), TEXT("mesh"), TEXT("physics_asset"), TEXT("face"), TEXT("clothes"), TEXT("grooms") };
			bool bKnown = false;
			for (const TCHAR* Name2 : Known)
			{
				bKnown |= Field.Key == Name2;
			}
			if (!bKnown)
			{
				OutError = FString::Printf(TEXT("character '%s': '%s' is not a field of a manifest"), *Name, *Field.Key);
				return false;
			}
		}
		return true;
	};
	TSharedPtr<FJsonObject> Named;
	if (!Load(OutCharacter, Named))
	{
		return false;
	}
	TSharedPtr<FJsonObject> Manifest = Named;
	FString Base;
	if (Named->TryGetStringField(TEXT("character"), Base))
	{
		if (!Load(Base, Manifest))
		{
			return false;
		}
		if (Manifest->HasField(TEXT("character")))
		{
			OutError = FString::Printf(TEXT("character '%s': '%s' names another character in its turn; one step only"), *OutCharacter, *Base);
			return false;
		}
		Manifest = MakeShared<FJsonObject>(*Manifest);
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Named->Values)
		{
			if (Field.Key != TEXT("character"))
			{
				Manifest->SetField(Field.Key, Field.Value);
			}
		}
	}
	FString Mesh, Face;
	if (!Manifest->TryGetStringField(TEXT("mesh"), Mesh) || Mesh.IsEmpty())
	{
		OutError = FString::Printf(TEXT("character '%s' has no 'mesh'"), *OutCharacter);
		return false;
	}
	const auto Switch = [&Body](const TCHAR* Field, bool& bOut)
	{
		const TSharedPtr<FJsonValue> Value = Body->TryGetField(Field);
		if (!Value.IsValid())
		{
			return true;
		}
		bOut = Value->Type == EJson::Boolean && Value->AsBool();
		return Value->Type == EJson::Boolean;
	};
	bool bClothes = true, bGrooms = true;
	if (!Switch(TEXT("clothes"), bClothes) || !Switch(TEXT("grooms"), bGrooms))
	{
		OutError = TEXT("'body.clothes' and 'body.grooms' are true or false");
		return false;
	}
	OutBody = MakeShared<FJsonObject>();
	OutBody->SetStringField(TEXT("mesh"), Mesh);
	FString PhysicsAsset;
	if (Manifest->TryGetStringField(TEXT("physics_asset"), PhysicsAsset))
	{
		OutBody->SetStringField(TEXT("physics_asset"), PhysicsAsset);
	}
	TArray<TSharedPtr<FJsonValue>> Meshes;
	if (Manifest->TryGetStringField(TEXT("face"), Face) && !Face.IsEmpty())
	{
		Meshes.Add(MakeShared<FJsonValueString>(Face));
	}
	const TArray<TSharedPtr<FJsonValue>>* Clothes = nullptr;
	if (bClothes && Manifest->TryGetArrayField(TEXT("clothes"), Clothes))
	{
		Meshes.Append(*Clothes);
	}
	OutBody->SetArrayField(TEXT("attached_meshes"), Meshes);
	const TArray<TSharedPtr<FJsonValue>>* Grooms = nullptr;
	if (bGrooms && Manifest->TryGetArrayField(TEXT("grooms"), Grooms))
	{
		OutBody->SetArrayField(TEXT("attached_grooms"), *Grooms);
	}
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Body->Values)
	{
		if (Field.Key != TEXT("character") && Field.Key != TEXT("clothes") && Field.Key != TEXT("grooms"))
		{
			OutBody->SetField(Field.Key, Field.Value);
		}
	}
	return true;
}

namespace
{
	bool ParseEvent(const TSharedPtr<FJsonObject>& Json, int32 Index, FScenarioEvent& OutEvent, FString& OutError)
	{
		if (!Json.IsValid())
		{
			OutError = FString::Printf(TEXT("events[%d] is not an object"), Index);
			return false;
		}
		if (!Json->TryGetNumberField(TEXT("t"), OutEvent.TimeS) || OutEvent.TimeS < 0.0)
		{
			OutError = FString::Printf(TEXT("events[%d].t must be a number >= 0"), Index);
			return false;
		}
		if (!Json->TryGetStringField(TEXT("type"), OutEvent.Type))
		{
			OutError = FString::Printf(TEXT("events[%d].type is missing"), Index);
			return false;
		}

		// The kind the type names, read once (AQ-5); a type of none is refused at the end.
		{
			static const TPair<const TCHAR*, EScenarioEventKind> Kinds[] = {
				{ TEXT("impulse"), EScenarioEventKind::Impulse }, { TEXT("prop_move"), EScenarioEventKind::PropMove },
				{ TEXT("pin"), EScenarioEventKind::Pin }, { TEXT("tone"), EScenarioEventKind::Tone }, { TEXT("step"), EScenarioEventKind::Step },
				{ TEXT("hand_target"), EScenarioEventKind::LimbTarget }, { TEXT("foot_target"), EScenarioEventKind::LimbTarget },
				{ TEXT("clip_pose"), EScenarioEventKind::ClipPose }, { TEXT("console"), EScenarioEventKind::Console },
				{ TEXT("edit_tuning_file"), EScenarioEventKind::EditTuningFile }, { TEXT("effector"), EScenarioEventKind::Effector },
				{ TEXT("viewer"), EScenarioEventKind::Viewer } };
			OutEvent.Kind = EScenarioEventKind::None;
			for (const TPair<const TCHAR*, EScenarioEventKind>& Each : Kinds)
			{
				OutEvent.Kind = OutEvent.Type == Each.Key ? Each.Value : OutEvent.Kind;
			}
		}

		if (OutEvent.Type == TEXT("impulse"))
		{
			FString Body;
			if (!Json->TryGetStringField(TEXT("body"), Body) || Body.IsEmpty())
			{
				OutError = FString::Printf(TEXT("events[%d].body is missing"), Index);
				return false;
			}
			OutEvent.Body = FName(*Body);

			if (!Json->TryGetNumberField(TEXT("impulse_ns"), OutEvent.ImpulseNs) || OutEvent.ImpulseNs <= 0.0)
			{
				OutError = FString::Printf(TEXT("events[%d].impulse_ns must be a number > 0"), Index);
				return false;
			}

			FVector Direction;
			if (!SandboxJson::TryGetVector(Json, TEXT("direction"), Direction) || Direction.IsNearlyZero())
			{
				OutError = FString::Printf(TEXT("events[%d].direction must be a non-zero [x, y, z]"), Index);
				return false;
			}
			OutEvent.Direction = Direction.GetSafeNormal();
			if (Json->HasField(TEXT("duration_s")) && (!Json->TryGetNumberField(TEXT("duration_s"), OutEvent.DurationS) || OutEvent.DurationS < 0.0))
			{
				OutError = FString::Printf(TEXT("events[%d].duration_s must be a number >= 0"), Index);
				return false;
			}
			return true;
		}

		if (OutEvent.Type == TEXT("prop_move"))
		{
			FString PropName;
			if (!Json->TryGetStringField(TEXT("prop"), PropName) || PropName.IsEmpty() ||
				!SandboxJson::TryGetVector(Json, TEXT("velocity_mps"), OutEvent.VelocityMps) || OutEvent.VelocityMps.Size2D() <= 0.0 ||
				!Json->TryGetNumberField(TEXT("duration_s"), OutEvent.DurationS) || OutEvent.DurationS <= 0.0 ||
				(Json->HasField(TEXT("ramp_s")) && (!Json->TryGetNumberField(TEXT("ramp_s"), OutEvent.RampS) || OutEvent.RampS < 0.0)))
			{
				OutError = FString::Printf(TEXT("events[%d]: 'prop_move' needs 'prop', a non-zero 'velocity_mps' [x, y, z] (x and y are used), 'duration_s' above 0 and optionally 'ramp_s'"), Index);
				return false;
			}
			OutEvent.Prop = FName(*PropName);
			return true;
		}

		if (OutEvent.Type == TEXT("pin"))
		{
			FString Body;
			if (!Json->TryGetStringField(TEXT("body"), Body) || Body.IsEmpty())
			{
				OutError = FString::Printf(TEXT("events[%d].body is missing"), Index);
				return false;
			}
			OutEvent.Body = FName(*Body);
			if (const TSharedPtr<FJsonValue> Lock = Json->TryGetField(TEXT("lock_rotation")))
			{
				// Checked by type: the JSON reader would take a number for a boolean.
				if (Lock->Type != EJson::Boolean)
				{
					OutError = FString::Printf(TEXT("events[%d].lock_rotation must be true or false"), Index);
					return false;
				}
				OutEvent.bLockRotation = Lock->AsBool();
			}
			if (const TSharedPtr<FJsonValue> Follow = Json->TryGetField(TEXT("follow_clip")))
			{
				if (Follow->Type != EJson::Boolean)
				{
					OutError = FString::Printf(TEXT("events[%d].follow_clip must be true or false"), Index);
					return false;
				}
				OutEvent.bFollowClip = Follow->AsBool();
				if (OutEvent.bFollowClip && !OutEvent.bLockRotation)
				{
					OutError = FString::Printf(TEXT("events[%d].follow_clip needs lock_rotation: a clip gives the pelvis an orientation too"), Index);
					return false;
				}
			}
			if (Json->HasField(TEXT("raise_cm")) && !Json->TryGetNumberField(TEXT("raise_cm"), OutEvent.RaiseCm))
			{
				OutError = FString::Printf(TEXT("events[%d].raise_cm must be a number"), Index);
				return false;
			}
			return true;
		}

		if (OutEvent.Type == TEXT("tone"))
		{
			if (!Json->TryGetStringField(TEXT("level"), OutEvent.ToneLevel) ||
				(OutEvent.ToneLevel != TEXT("limp") && OutEvent.ToneLevel != TEXT("relaxed") && OutEvent.ToneLevel != TEXT("ready") && OutEvent.ToneLevel != TEXT("braced")) ||
				!Json->TryGetNumberField(TEXT("duration_s"), OutEvent.DurationS) || OutEvent.DurationS < 0.0)
			{
				OutError = FString::Printf(TEXT("events[%d]: 'tone' needs 'level' (limp, relaxed, ready or braced) and 'duration_s' (0 lets go)"), Index);
				return false;
			}
			return true;
		}

		if (OutEvent.Type == TEXT("step"))
		{
			FString Body;
			if (!Json->TryGetStringField(TEXT("body"), Body) || Body.IsEmpty())
			{
				OutError = FString::Printf(TEXT("events[%d].body is missing"), Index);
				return false;
			}
			OutEvent.Body = FName(*Body);
			if (!SandboxJson::TryGetVector(Json, TEXT("offset_cm"), OutEvent.OffsetCm))
			{
				OutError = FString::Printf(TEXT("events[%d].offset_cm must be [x, y, z]"), Index);
				return false;
			}
			return true;
		}

		if (OutEvent.Type == TEXT("hand_target"))
		{
			// The same as a foot's, for an arm: the runner places a limb's end, whichever it is.
			OutEvent.Type = TEXT("foot_target");
		}
		if (OutEvent.Type == TEXT("foot_target"))
		{
			FString Body;
			if (!Json->TryGetStringField(TEXT("body"), Body) || Body.IsEmpty())
			{
				OutError = FString::Printf(TEXT("events[%d].body is missing"), Index);
				return false;
			}
			OutEvent.Body = FName(*Body);
			if (!SandboxJson::TryGetVector(Json, TEXT("offset_cm"), OutEvent.OffsetCm))
			{
				OutError = FString::Printf(TEXT("events[%d].offset_cm must be [x, y, z]"), Index);
				return false;
			}
			if (!Json->TryGetNumberField(TEXT("weight"), OutEvent.Weight) || OutEvent.Weight < 0.0 || OutEvent.Weight > 1.0)
			{
				OutError = FString::Printf(TEXT("events[%d].weight must be a number from 0 to 1"), Index);
				return false;
			}
			return true;
		}

		if (OutEvent.Type == TEXT("clip_pose"))
		{
			if (const TSharedPtr<FJsonValue> Release = Json->TryGetField(TEXT("release")))
			{
				// Checked by type: the JSON reader would take a number for a boolean.
				if (Release->Type != EJson::Boolean)
				{
					OutError = FString::Printf(TEXT("events[%d].release must be true or false"), Index);
					return false;
				}
				OutEvent.bRelease = Release->AsBool();
			}
			if (OutEvent.bRelease)
			{
				return true;
			}
			if (!Json->TryGetStringField(TEXT("clip"), OutEvent.Clip) || OutEvent.Clip.TrimStartAndEnd().IsEmpty())
			{
				OutError = FString::Printf(TEXT("events[%d].clip must be the path of an animation sequence"), Index);
				return false;
			}
			if (!Json->TryGetNumberField(TEXT("time_s"), OutEvent.ClipTimeS) || OutEvent.ClipTimeS < 0.0)
			{
				OutError = FString::Printf(TEXT("events[%d].time_s must be a number >= 0"), Index);
				return false;
			}
			if (Json->HasField(TEXT("rate")) && (!Json->TryGetNumberField(TEXT("rate"), OutEvent.ClipRate) || OutEvent.ClipRate < 0.0))
			{
				OutError = FString::Printf(TEXT("events[%d].rate must be a number >= 0"), Index);
				return false;
			}
			if (Json->HasField(TEXT("lead")) && (!Json->TryGetNumberField(TEXT("lead"), OutEvent.ClipLead) || OutEvent.ClipLead < 0.0 || OutEvent.ClipLead > 1.0))
			{
				OutError = FString::Printf(TEXT("events[%d].lead must be a number from 0 to 1"), Index);
				return false;
			}
			if (Json->HasField(TEXT("then")))
			{
				const TSharedPtr<FJsonObject>* Then = nullptr;
				if (OutEvent.ClipLead <= 0.0 || !Json->TryGetObjectField(TEXT("then"), Then) || !(*Then)->TryGetStringField(TEXT("clip"), OutEvent.ThenClip) ||
					!(*Then)->TryGetNumberField(TEXT("leave_s"), OutEvent.ThenLeaveS) || !(*Then)->TryGetNumberField(TEXT("from_s"), OutEvent.ThenFromS) ||
					OutEvent.ThenLeaveS < 0.0 || OutEvent.ThenFromS < 0.0)
				{
					OutError = FString::Printf(TEXT("events[%d].then must be {\"clip\", \"leave_s\", \"from_s\"} on a clip_pose with a lead"), Index);
					return false;
				}
			}
			if (const TSharedPtr<FJsonValue> AtEnd = Json->TryGetField(TEXT("release_at_end")))
			{
				if (AtEnd->Type != EJson::Boolean || OutEvent.ClipLead <= 0.0)
				{
					OutError = FString::Printf(TEXT("events[%d].release_at_end must be true or false, on a clip_pose with a lead"), Index);
					return false;
				}
				OutEvent.bReleaseAtEnd = AtEnd->AsBool();
			}
			return true;
		}

		if (OutEvent.Type == TEXT("console"))
		{
			if (!Json->TryGetStringField(TEXT("command"), OutEvent.Command) || OutEvent.Command.TrimStartAndEnd().IsEmpty())
			{
				OutError = FString::Printf(TEXT("events[%d].command is missing"), Index);
				return false;
			}
			return true;
		}

		if (OutEvent.Type == TEXT("edit_tuning_file"))
		{
			const TSharedPtr<FJsonObject>* Values = nullptr;
			if (!Json->TryGetObjectField(TEXT("values"), Values) || (*Values)->Values.Num() == 0)
			{
				OutError = FString::Printf(TEXT("events[%d].values must be an object of tuning names and numbers"), Index);
				return false;
			}
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Entry : (*Values)->Values)
			{
				double Value = 0.0;
				if (!Entry.Value.IsValid() || Entry.Value->Type != EJson::Number || !Entry.Value->TryGetNumber(Value))
				{
					OutError = FString::Printf(TEXT("events[%d].values.%s must be a number"), Index, *Entry.Key);
					return false;
				}
				OutEvent.Values.Emplace(Entry.Key, Value);
			}
			return true;
		}

		// R10, step 1: "viewer" is the player's head as the body is told of it, a path as an effector's (a single key: a place), with
		// "at_bone" (its keys after the first measured from where that body is as the event begins); it has no hand, no grip, no follow.
		if (OutEvent.Type == TEXT("effector") || OutEvent.Type == TEXT("viewer"))
		{
			const bool bViewer = OutEvent.Type == TEXT("viewer");
			FString Effector;
			if (bViewer)
			{
				Effector = ScenarioViewer::Name.ToString();
				if (Json->HasField(TEXT("effector")) || Json->HasField(TEXT("follow_bone_s")))
				{
					OutError = FString::Printf(TEXT("events[%d]: a viewer has no 'effector' and no 'follow_bone_s'"), Index);
					return false;
				}
			}
			else if (!Json->TryGetStringField(TEXT("effector"), Effector) || !SandboxEffectors::IsKnown(FName(*Effector)))
			{
				OutError = FString::Printf(TEXT("events[%d].effector must be \"hand_left\", \"hand_right\", \"foot_left\", \"foot_right\" or \"body\""), Index);
				return false;
			}
			OutEvent.Effector = FName(*Effector);
			FString AtBone;
			if (Json->HasField(TEXT("at_bone")))
			{
				if (!Json->TryGetStringField(TEXT("at_bone"), AtBone) || AtBone.IsEmpty())
				{
					OutError = FString::Printf(TEXT("events[%d].at_bone must be the name of a body of the character"), Index);
					return false;
				}
				OutEvent.AtBone = FName(*AtBone);
			}
			if (Json->HasField(TEXT("follow_bone_s")))
			{
				const TSharedPtr<FJsonValue> Follow = Json->TryGetField(TEXT("follow_bone_s"));
				if (OutEvent.AtBone.IsNone() || !Follow.IsValid() || Follow->Type != EJson::Number || Follow->AsNumber() < 0.0)
				{
					OutError = FString::Printf(TEXT("events[%d].follow_bone_s must be a number of seconds, 0 or more, with at_bone"), Index);
					return false;
				}
				OutEvent.FollowBoneS = Follow->AsNumber();
			}
			if (Json->HasField(TEXT("at_prop")))
			{
				FString AtProp;
				if (!Json->TryGetStringField(TEXT("at_prop"), AtProp) || AtProp.IsEmpty() || !OutEvent.AtBone.IsNone())
				{
					OutError = FString::Printf(TEXT("events[%d].at_prop must be the name of a prop, and not with at_bone"), Index);
					return false;
				}
				OutEvent.AtProp = FName(*AtProp);
			}
			if (Json->HasField(TEXT("turn_with_prop")))
			{
				if (OutEvent.AtProp.IsNone() || !Json->TryGetBoolField(TEXT("turn_with_prop"), OutEvent.bTurnWithProp))
				{
					OutError = FString::Printf(TEXT("events[%d].turn_with_prop must be true or false, with at_prop"), Index);
					return false;
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* Path = nullptr;
			if (!Json->TryGetArrayField(TEXT("path"), Path) || Path->Num() == 0)
			{
				OutError = FString::Printf(TEXT("events[%d].path must be a list of keys"), Index);
				return false;
			}
			for (int32 KeyIndex = 0; KeyIndex < Path->Num(); ++KeyIndex)
			{
				const TSharedPtr<FJsonObject>* Key = nullptr;
				FSandboxPathKey& Out = OutEvent.Path.AddDefaulted_GetRef();
				if (!(*Path)[KeyIndex].IsValid() || !(*Path)[KeyIndex]->TryGetObject(Key) ||
					!(*Key)->TryGetNumberField(TEXT("t"), Out.TimeS) || !SandboxJson::TryGetVector(*Key, TEXT("location_cm"), Out.Location))
				{
					OutError = FString::Printf(TEXT("events[%d].path[%d] needs 't' and 'location_cm' [x, y, z]"), Index, KeyIndex);
					return false;
				}
				// A key without a rotation keeps the one before it.
				if ((*Key)->HasField(TEXT("rotation_deg")))
				{
					FVector PitchYawRoll;
					if (!SandboxJson::TryGetVector(*Key, TEXT("rotation_deg"), PitchYawRoll))
					{
						OutError = FString::Printf(TEXT("events[%d].path[%d].rotation_deg must be [pitch, yaw, roll]"), Index, KeyIndex);
						return false;
					}
					Out.Rotation = FRotator(PitchYawRoll.X, PitchYawRoll.Y, PitchYawRoll.Z).Quaternion();
				}
				else if (KeyIndex > 0)
				{
					Out.Rotation = OutEvent.Path[KeyIndex - 1].Rotation;
				}
				// And so with the grip: 1 a fist, which a scripted hand is unless told, 0 an open hand.
				if ((*Key)->HasField(TEXT("grip")))
				{
					double Grip = 0.0;
					if (!(*Key)->TryGetNumberField(TEXT("grip"), Grip) || Grip < 0.0 || Grip > 1.0)
					{
						OutError = FString::Printf(TEXT("events[%d].path[%d].grip must be a number from 0 (open) to 1 (fist)"), Index, KeyIndex);
						return false;
					}
					Out.Grip = static_cast<float>(Grip);
				}
				else if (KeyIndex > 0)
				{
					Out.Grip = OutEvent.Path[KeyIndex - 1].Grip;
				}
			}
			// The same checks the source makes when the path is played: first key at 0, times increasing.
			FSandboxScriptedTargetSource Probe;
			FString PathError;
			if (!Probe.AddPath(OutEvent.Effector, OutEvent.TimeS, OutEvent.Path, PathError))
			{
				OutError = FString::Printf(TEXT("events[%d].path: %s"), Index, *PathError);
				return false;
			}
			return true;
		}

		OutError = FString::Printf(TEXT("events[%d].type '%s' is not supported"), Index, *OutEvent.Type);
		return false;
	}
}

bool FScenarioSpec::FromJson(const TSharedPtr<FJsonObject>& Json, FScenarioSpec& OutSpec, FString& OutError)
{
	OutSpec = FScenarioSpec();
	if (!Json.IsValid())
	{
		OutError = TEXT("Scenario is not a JSON object");
		return false;
	}

	if (!Json->TryGetStringField(TEXT("name"), OutSpec.Name) || OutSpec.Name.IsEmpty())
	{
		OutError = TEXT("'name' is missing");
		return false;
	}
	if (!Json->TryGetNumberField(TEXT("duration_s"), OutSpec.DurationS) || OutSpec.DurationS <= 0.0)
	{
		OutError = TEXT("'duration_s' must be a number > 0");
		return false;
	}
	if (Json->HasField(TEXT("fixed_fps")))
	{
		if (!Json->TryGetNumberField(TEXT("fixed_fps"), OutSpec.FixedFps) || OutSpec.FixedFps < 1 || OutSpec.FixedFps > 1000)
		{
			OutError = TEXT("'fixed_fps' must be an integer between 1 and 1000");
			return false;
		}
	}
	if (Json->HasField(TEXT("end_when_standing_s")))
	{
		if (!Json->TryGetNumberField(TEXT("end_when_standing_s"), OutSpec.EndWhenStandingS) || OutSpec.EndWhenStandingS <= 0.0)
		{
			OutError = TEXT("'end_when_standing_s' must be a number > 0");
			return false;
		}
	}
	if (Json->HasField(TEXT("pose_prior")) && (!Json->TryGetStringField(TEXT("pose_prior"), OutSpec.PosePrior) || OutSpec.PosePrior.IsEmpty()))
	{
		OutError = TEXT("'pose_prior' must be the path of a pose database");
		return false;
	}
	if (Json->HasField(TEXT("pose_prior_clips")) &&
		(!Json->TryGetStringArrayField(TEXT("pose_prior_clips"), OutSpec.PosePriorClips) || OutSpec.PosePriorClips.Num() == 0 || OutSpec.PosePrior.IsEmpty()))
	{
		OutError = TEXT("'pose_prior_clips' must be a list of animation paths, beside the 'pose_prior' to write");
		return false;
	}
	if (Json->HasField(TEXT("lag_probe")))
	{
		const TSharedPtr<FJsonObject>* Probe = nullptr;
		if (!Json->TryGetObjectField(TEXT("lag_probe"), Probe) || !Probe || !(*Probe)->TryGetStringArrayField(TEXT("joints"), OutSpec.LagProbeJoints) ||
			OutSpec.LagProbeJoints.Num() == 0 || !(*Probe)->TryGetNumberField(TEXT("from_s"), OutSpec.LagProbeFromS) ||
			!(*Probe)->TryGetNumberField(TEXT("to_s"), OutSpec.LagProbeToS) || OutSpec.LagProbeToS <= OutSpec.LagProbeFromS)
		{
			OutError = TEXT("'lag_probe' must be {\"joints\": [bone, ...], \"from_s\": a time, \"to_s\": a later time}");
			return false;
		}
	}
	if (Json->HasField(TEXT("checkpoint_interval_s")))
	{
		if (!Json->TryGetNumberField(TEXT("checkpoint_interval_s"), OutSpec.CheckpointIntervalS) || OutSpec.CheckpointIntervalS <= 0.0)
		{
			OutError = TEXT("'checkpoint_interval_s' must be a number > 0");
			return false;
		}
	}

	Json->TryGetStringField(TEXT("map"), OutSpec.MapPath);

	if (Json->HasField(TEXT("props")))
	{
		const TArray<TSharedPtr<FJsonValue>>* Props = nullptr;
		if (!Json->TryGetArrayField(TEXT("props"), Props))
		{
			OutError = TEXT("'props' must be a list of things with mass");
			return false;
		}
		for (int32 Index = 0; Index < Props->Num(); ++Index)
		{
			const TSharedPtr<FJsonObject>* Prop = nullptr;
			FScenarioProp& Out = OutSpec.Props.AddDefaulted_GetRef();
			FString Name;
			const bool bObject = (*Props)[Index].IsValid() && (*Props)[Index]->TryGetObject(Prop) && Prop && (*Prop).IsValid();
			const bool bShaped = bObject && (*Prop)->TryGetStringField(TEXT("shape"), Out.Shape);
			const int32 Kinds = bObject ? ((*Prop)->HasField(TEXT("boxes")) ? 1 : 0) + ((*Prop)->HasField(TEXT("size_cm")) ? 1 : 0) + (bShaped ? 1 : 0) : 0;
			const bool bMassGiven = bObject && (*Prop)->HasField(TEXT("mass_kg"));
			if (!bObject || !(*Prop)->TryGetStringField(TEXT("name"), Name) || Name.IsEmpty() ||
				(!bShaped && !bMassGiven) || (bMassGiven && !(*Prop)->TryGetNumberField(TEXT("mass_kg"), Out.MassKg)) ||
				!SandboxJson::TryGetVector(*Prop, TEXT("location_cm"), Out.LocationCm) || Kinds != 1 ||
				((*Prop)->HasField(TEXT("size_cm")) && !SandboxJson::TryGetVector(*Prop, TEXT("size_cm"), Out.SizeCm)))
			{
				OutError = FString::Printf(TEXT("props[%d] needs 'name', 'mass_kg', 'location_cm' [x, y, z] and one of 'size_cm' [x, y, z] (a box, location_cm is its middle), 'boxes' or 'shape' (Specs/props/<shape>.json, which may give the mass)"), Index);
				return false;
			}
			Out.Name = FName(*Name);
			const TArray<TSharedPtr<FJsonValue>>* Boxes = nullptr;
			if ((*Prop)->HasField(TEXT("boxes")))
			{
				if (!(*Prop)->TryGetArrayField(TEXT("boxes"), Boxes) || Boxes->Num() == 0)
				{
					OutError = FString::Printf(TEXT("props[%d] '%s': 'boxes' must list at least one box"), Index, *Name);
					return false;
				}
				for (int32 BoxIndex = 0; BoxIndex < Boxes->Num(); ++BoxIndex)
				{
					const TSharedPtr<FJsonObject>* BoxJson = nullptr;
					FScenarioPropBox& Box = Out.Boxes.AddDefaulted_GetRef();
					if (!(*Boxes)[BoxIndex].IsValid() || !(*Boxes)[BoxIndex]->TryGetObject(BoxJson) || !SandboxJson::TryGetVector(*BoxJson, TEXT("center_cm"), Box.CenterCm) ||
						!SandboxJson::TryGetVector(*BoxJson, TEXT("size_cm"), Box.SizeCm) || Box.SizeCm.GetMin() < 1.0 || Box.SizeCm.GetMax() > 1000.0)
					{
						OutError = FString::Printf(TEXT("props[%d] '%s': boxes[%d] needs 'center_cm' [x, y, z] (from the thing's origin) and 'size_cm' [x, y, z], edges from 1 to 1000 cm"), Index, *Name, BoxIndex);
						return false;
					}
				}
			}
			if ((*Prop)->HasField(TEXT("handle_cm")))
			{
				FVector Handle;
				if (SandboxJson::TryGetVector(*Prop, TEXT("handle_cm"), Handle))
				{
					Out.HandleCm = Handle;
				}
			}
			if (!ReadPropSurface(*Prop, FString::Printf(TEXT("props[%d] '%s'"), Index, *Name), Out, OutError))
			{
				return false;
			}
			if (bShaped && !ReadPropShape(Out, bMassGiven, OutError))
			{
				return false;
			}
			if (Out.RollResistance.IsSet() && !bShaped)
			{
				OutError = FString::Printf(TEXT("props[%d] '%s': surface.roll_resistance is for a turned thing (a 'shape') only"), Index, *Name);
				return false;
			}
			if ((Out.Boxes.Num() == 0 && !bShaped && (Out.SizeCm.GetMin() < 1.0 || Out.SizeCm.GetMax() > 1000.0)) || Out.MassKg <= 0.0 || Out.MassKg > 1000.0)
			{
				OutError = FString::Printf(TEXT("props[%d] '%s': edges from 1 to 1000 cm and a mass above 0 and up to 1000 kg"), Index, *Name);
				return false;
			}
			if ((*Prop)->HasField(TEXT("rotation_deg")))
			{
				FVector PitchYawRoll;
				if (!SandboxJson::TryGetVector(*Prop, TEXT("rotation_deg"), PitchYawRoll))
				{
					OutError = FString::Printf(TEXT("props[%d].rotation_deg must be [pitch, yaw, roll]"), Index);
					return false;
				}
				Out.Rotation = FRotator(PitchYawRoll.X, PitchYawRoll.Y, PitchYawRoll.Z);
			}
			if ((*Prop)->HasField(TEXT("handle_cm")))
			{
				FVector Handle;
				if (!SandboxJson::TryGetVector(*Prop, TEXT("handle_cm"), Handle))
				{
					OutError = FString::Printf(TEXT("props[%d].handle_cm must be [x, y, z], a point of the thing from its middle"), Index);
					return false;
				}
				Out.HandleCm = Handle;
			}
			for (int32 Other = 0; Other < Index; ++Other)
			{
				if (OutSpec.Props[Other].Name == Out.Name)
				{
					OutError = FString::Printf(TEXT("props[%d]: there is a prop named '%s' already"), Index, *Name);
					return false;
				}
			}
		}
	}

	if (!OutSpec.AddRoomProps(OutError))
	{
		return false;
	}

	if (Json->HasField(TEXT("recording")))
	{
		if (!Json->TryGetStringField(TEXT("recording"), OutSpec.Recording) || OutSpec.Recording.IsEmpty())
		{
			OutError = TEXT("'recording' must be the path of a recording of the hands");
			return false;
		}
	}
	if (Json->HasField(TEXT("recording_start_s")))
	{
		if (OutSpec.Recording.IsEmpty() || !Json->TryGetNumberField(TEXT("recording_start_s"), OutSpec.RecordingStartS) || OutSpec.RecordingStartS < 0.0)
		{
			OutError = TEXT("'recording_start_s' must be a number >= 0, in a scenario with a 'recording'");
			return false;
		}
	}

	const TSharedPtr<FJsonObject>* BodyField = nullptr;
	if (!Json->TryGetObjectField(TEXT("body"), BodyField))
	{
		OutError = TEXT("'body' object is missing");
		return false;
	}
	TSharedPtr<FJsonObject> Resolved;
	if (!ResolveCharacter(*BodyField, Resolved, OutSpec.Character, OutError))
	{
		return false;
	}
	const TSharedPtr<FJsonObject>* Body = &Resolved;
	if (!(*Body)->TryGetStringField(TEXT("mesh"), OutSpec.MeshPath) || OutSpec.MeshPath.IsEmpty())
	{
		OutError = TEXT("'body.mesh' is missing");
		return false;
	}
	(*Body)->TryGetStringField(TEXT("physics_asset"), OutSpec.PhysicsAssetPath);
	if ((*Body)->HasField(TEXT("location_cm")) && !SandboxJson::TryGetVector(*Body, TEXT("location_cm"), OutSpec.SpawnLocationCm))
	{
		OutError = TEXT("'body.location_cm' must be [x, y, z]");
		return false;
	}
	if ((*Body)->HasField(TEXT("rotation_deg")))
	{
		FVector PitchYawRoll;
		if (!SandboxJson::TryGetVector(*Body, TEXT("rotation_deg"), PitchYawRoll))
		{
			OutError = TEXT("'body.rotation_deg' must be [pitch, yaw, roll]");
			return false;
		}
		OutSpec.SpawnRotation = FRotator(PitchYawRoll.X, PitchYawRoll.Y, PitchYawRoll.Z);
	}
	if ((*Body)->HasField(TEXT("laid_deg")))
	{
		if (!(*Body)->TryGetNumberField(TEXT("laid_deg"), OutSpec.LaidTurnDeg) || FMath::Abs(OutSpec.LaidTurnDeg) > 180.0)
		{
			OutError = TEXT("'body.laid_deg' must be a number of degrees from -180 to 180");
			return false;
		}
		// The body is spawned standing on the floor and laid there: a controller takes the height it starts at for its floor.
		if (!(*Body)->HasField(TEXT("location_cm")) || !FMath::IsNearlyZero(OutSpec.SpawnLocationCm.Z))
		{
			OutError = TEXT("'body.laid_deg' needs 'body.location_cm' with z 0: the body is spawned standing on the floor, then laid down");
			return false;
		}
		OutSpec.bLaid = true;
	}
	if ((*Body)->HasField(TEXT("laid_height_cm")))
	{
		if (!OutSpec.bLaid || !(*Body)->TryGetNumberField(TEXT("laid_height_cm"), OutSpec.LaidHeightCm) || OutSpec.LaidHeightCm < 0.0)
		{
			OutError = TEXT("'body.laid_height_cm' must be a height of 0 cm or more, beside 'body.laid_deg'");
			return false;
		}
	}

	const TArray<TSharedPtr<FJsonValue>>* Attached = nullptr;
	if ((*Body)->TryGetArrayField(TEXT("attached_meshes"), Attached))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Attached)
		{
			FString Path;
			if (!Value.IsValid() || !Value->TryGetString(Path) || Path.IsEmpty())
			{
				OutError = TEXT("'body.attached_meshes' must be an array of mesh paths");
				return false;
			}
			OutSpec.AttachedMeshPaths.Add(Path);
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* Grooms = nullptr;
	if ((*Body)->TryGetArrayField(TEXT("attached_grooms"), Grooms))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Grooms)
		{
			FScenarioSpec::FGroom Groom;
			const TSharedPtr<FJsonObject>* Object = nullptr;
			bool bOk = Value.IsValid() && (Value->TryGetString(Groom.Binding) || Value->TryGetObject(Object));
			if (bOk && Object)
			{
				bOk = (*Object)->TryGetStringField(TEXT("binding"), Groom.Binding);
				const TArray<TSharedPtr<FJsonValue>>* Materials = nullptr;
				if (bOk && (*Object)->TryGetArrayField(TEXT("materials"), Materials))
				{
					for (const TSharedPtr<FJsonValue>& Material : *Materials)
					{
						FString MaterialPath;
						bOk &= Material.IsValid() && Material->TryGetString(MaterialPath) && !MaterialPath.IsEmpty();
						Groom.Materials.Add(MaterialPath);
					}
				}
			}
			if (!bOk || Groom.Binding.IsEmpty())
			{
				OutError = TEXT("'body.attached_grooms' must be an array of groom binding asset paths or {\"binding\": path, \"materials\": [paths]}");
				return false;
			}
			OutSpec.AttachedGrooms.Add(MoveTemp(Groom));
		}
	}
	if ((*Body)->HasField(TEXT("face_controls")))
	{
		const auto ReadControls = [](const TSharedPtr<FJsonObject>& Object, FSandboxFaceKey& Key) -> bool
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Field : Object->Values)
			{
				double Value = 0.0;
				if (!Field.Value.IsValid() || Field.Value->Type != EJson::Number || !Field.Value->TryGetNumber(Value))
				{
					return false;
				}
				Key.Controls.Add(Field.Key, Value);
			}
			return true;
		};
		const TSharedPtr<FJsonObject>* Held = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Keys = nullptr;
		bool bRead = false;
		if ((*Body)->TryGetObjectField(TEXT("face_controls"), Held))
		{
			bRead = ReadControls(*Held, OutSpec.FaceKeys.AddDefaulted_GetRef());
		}
		else if ((*Body)->TryGetArrayField(TEXT("face_controls"), Keys) && !Keys->IsEmpty())
		{
			bRead = true;
			for (const TSharedPtr<FJsonValue>& Value : *Keys)
			{
				const TSharedPtr<FJsonObject>* KeyObject = nullptr;
				const TSharedPtr<FJsonObject>* Controls = nullptr;
				FSandboxFaceKey& Key = OutSpec.FaceKeys.AddDefaulted_GetRef();
				if (!Value.IsValid() || !Value->TryGetObject(KeyObject) || !(*KeyObject)->TryGetNumberField(TEXT("time_s"), Key.TimeS) ||
					!(*KeyObject)->TryGetObjectField(TEXT("controls"), Controls) || !ReadControls(*Controls, Key))
				{
					bRead = false;
					break;
				}
			}
		}
		if (!bRead)
		{
			OutError = TEXT("'body.face_controls' must be an object of control names and values, or keys [{\"time_s\": t, \"controls\": {...}}]");
			return false;
		}
	}
	if ((*Body)->HasField(TEXT("face_probe")))
	{
		const TArray<TSharedPtr<FJsonValue>>* Moments = nullptr;
		bool bRead = (*Body)->TryGetArrayField(TEXT("face_probe"), Moments) && !Moments->IsEmpty();
		for (int32 Index = 0; bRead && Index < Moments->Num(); ++Index)
		{
			const TSharedPtr<FJsonObject>* Moment = nullptr;
			FScenarioSpec::FFaceProbeMoment& Out = OutSpec.FaceProbe.AddDefaulted_GetRef();
			bRead = (*Moments)[Index].IsValid() && (*Moments)[Index]->TryGetObject(Moment) && (*Moment)->TryGetNumberField(TEXT("t"), Out.TimeS) &&
				Out.TimeS >= 0.0 && (*Moment)->TryGetStringField(TEXT("label"), Out.Label) && !Out.Label.IsEmpty();
		}
		if (!bRead)
		{
			OutError = TEXT("'body.face_probe' must be moments [{\"t\": seconds, \"label\": \"name\"}, ...]");
			return false;
		}
		if (OutSpec.FaceKeys.IsEmpty())
		{
			OutError = TEXT("'body.face_probe' needs 'body.face_controls': it reads a face posed by its rig");
			return false;
		}
	}
	if (const TSharedPtr<FJsonValue> Simulate = (*Body)->TryGetField(TEXT("simulate")))
	{
		if (Simulate->Type != EJson::Boolean)
		{
			OutError = TEXT("'body.simulate' must be true or false");
			return false;
		}
		OutSpec.bSimulate = Simulate->AsBool();
	}
	if (OutSpec.bLaid && !OutSpec.bSimulate)
	{
		OutError = TEXT("'body.laid_deg' needs a simulated body: a kinematic one is put back where its pose has it");
		return false;
	}

	if (const TSharedPtr<FJsonValue> GetUp = (*Body)->TryGetField(TEXT("get_up")))
	{
		if (GetUp->Type != EJson::Boolean)
		{
			OutError = TEXT("'body.get_up' must be true or false");
			return false;
		}
		OutSpec.bGetUp = GetUp->AsBool();
	}
	if (const TSharedPtr<FJsonValue> Perception = (*Body)->TryGetField(TEXT("perception")))
	{
		if (Perception->Type != EJson::Boolean)
		{
			OutError = TEXT("'body.perception' must be true or false");
			return false;
		}
		OutSpec.bPerception = Perception->AsBool();
	}
	// R10, step 2: the seed the body's choices draw from (0, or none: nothing is drawn, each choice its fixed answer).
	if (const TSharedPtr<FJsonValue> Seed = Json->TryGetField(TEXT("seed")))
	{
		if (Seed->Type != EJson::Number || Seed->AsNumber() < 0.0 || Seed->AsNumber() > 2147483647.0 || Seed->AsNumber() != FMath::FloorToDouble(Seed->AsNumber()))
		{
			OutError = TEXT("'seed' must be a whole number from 0 (nothing drawn) up");
			return false;
		}
		OutSpec.Seed = static_cast<int32>(Seed->AsNumber());
	}

	if ((*Body)->HasField(TEXT("control")))
	{
		FString Control;
		(*Body)->TryGetStringField(TEXT("control"), Control);
		if (Control == TEXT("active"))
		{
			OutSpec.Control = EScenarioBodyControl::Active;
		}
		else if (Control != TEXT("passive"))
		{
			OutError = TEXT("'body.control' must be \"passive\" or \"active\"");
			return false;
		}
		if (OutSpec.Control == EScenarioBodyControl::Active && !OutSpec.bSimulate)
		{
			OutError = TEXT("'body.control' \"active\" needs a simulated body ('body.simulate' must not be false)");
			return false;
		}
	}

	if (Json->HasField(TEXT("settle_s")))
	{
		if (!Json->TryGetNumberField(TEXT("settle_s"), OutSpec.SettleS) || OutSpec.SettleS < 0.0)
		{
			OutError = TEXT("'settle_s' must be a number >= 0");
			return false;
		}
	}

	const TSharedPtr<FJsonObject>* Camera = nullptr;
	if (Json->TryGetObjectField(TEXT("camera"), Camera))
	{
		if (!SandboxJson::TryGetVector(*Camera, TEXT("location_cm"), OutSpec.CameraLocationCm) ||
			!SandboxJson::TryGetVector(*Camera, TEXT("look_at_cm"), OutSpec.CameraLookAtCm))
		{
			OutError = TEXT("'camera' needs 'location_cm' and 'look_at_cm', each [x, y, z]");
			return false;
		}
		if ((*Camera)->HasField(TEXT("fov_deg")) && (!(*Camera)->TryGetNumberField(TEXT("fov_deg"), OutSpec.CameraFovDeg) ||
			OutSpec.CameraFovDeg < 5.0 || OutSpec.CameraFovDeg > 170.0))
		{
			OutError = TEXT("'camera.fov_deg' must be between 5 and 170 degrees");
			return false;
		}
		if ((*Camera)->HasField(TEXT("follow")) && !(*Camera)->TryGetBoolField(TEXT("follow"), OutSpec.bCameraFollow))
		{
			OutError = TEXT("'camera.follow' must be true or false");
			return false;
		}
		OutSpec.bHasCamera = true;
	}

	const TArray<TSharedPtr<FJsonValue>>* Events = nullptr;
	if (Json->TryGetArrayField(TEXT("events"), Events))
	{
		for (int32 Index = 0; Index < Events->Num(); ++Index)
		{
			FScenarioEvent Event;
			const TSharedPtr<FJsonValue>& Value = (*Events)[Index];
			if (!ParseEvent(Value.IsValid() ? Value->AsObject() : nullptr, Index, Event, OutError))
			{
				return false;
			}
			OutSpec.Events.Add(Event);
		}
		// Stable sort keeps file order for events that share a timestamp.
		OutSpec.Events.StableSort([](const FScenarioEvent& A, const FScenarioEvent& B) { return A.TimeS < B.TimeS; });
	}

	const TSharedPtr<FJsonObject>* Expect = nullptr;
	if (Json->TryGetObjectField(TEXT("expect"), Expect))
	{
		const TPair<const TCHAR*, TOptional<double>*> Fields[] = {
			{ TEXT("max_physics_step_mean_ms"), &OutSpec.Expect.MaxPhysicsStepMeanMs },
			{ TEXT("min_fall_time_s"), &OutSpec.Expect.MinFallTimeS },
			{ TEXT("tuning_changes"), &OutSpec.Expect.TuningChanges },
			{ TEXT("min_effector_final_force_n"), &OutSpec.Expect.MinEffectorFinalForceN },
			{ TEXT("max_effector_final_force_n"), &OutSpec.Expect.MaxEffectorFinalForceN },
			{ TEXT("min_effector_impact_speed_mps"), &OutSpec.Expect.MinEffectorImpactSpeedMps },
			{ TEXT("min_struck_displacement_cm"), &OutSpec.Expect.MinStruckDisplacementCm },
			{ TEXT("min_prop_travel_cm"), &OutSpec.Expect.MinPropTravelCm },
			{ TEXT("max_prop_travel_cm"), &OutSpec.Expect.MaxPropTravelCm },
			{ TEXT("max_prop_speed_mps"), &OutSpec.Expect.MaxPropSpeedMps },
			{ TEXT("min_com_margin_cm"), &OutSpec.Expect.MinComMarginCm },
			{ TEXT("min_capture_margin_cm"), &OutSpec.Expect.MinCaptureMarginCm },
			{ TEXT("max_rest_after_fall_s"), &OutSpec.Expect.MaxRestAfterFallS },
			{ TEXT("max_pose_error_mean_deg"), &OutSpec.Expect.MaxPoseErrorMeanDeg },
			{ TEXT("min_pose_offset_deg"), &OutSpec.Expect.MinPoseOffsetDeg },
			{ TEXT("max_foot_target_error_cm"), &OutSpec.Expect.MaxFootTargetErrorCm },
			{ TEXT("max_assist_force_share_mean"), &OutSpec.Expect.MaxAssistForceShareMean },
			{ TEXT("max_landing_error_cm"), &OutSpec.Expect.MaxLandingErrorCm },
			{ TEXT("max_recovery_steps"), &OutSpec.Expect.MaxRecoverySteps },
			{ TEXT("min_recovery_steps"), &OutSpec.Expect.MinRecoverySteps },
			{ TEXT("min_follow_steps"), &OutSpec.Expect.MinFollowSteps },
			{ TEXT("max_feet_fore_aft_cm"), &OutSpec.Expect.MaxFeetForeAftCm },
			{ TEXT("max_support_knee_deg"), &OutSpec.Expect.MaxSupportKneeDeg },
			{ TEXT("max_flinches"), &OutSpec.Expect.MaxFlinches },
			{ TEXT("min_get_ups"), &OutSpec.Expect.MinGetUps },
			{ TEXT("max_get_ups"), &OutSpec.Expect.MaxGetUps },
			{ TEXT("max_get_up_attempts"), &OutSpec.Expect.MaxGetUpAttempts },
			{ TEXT("min_get_up_attempts"), &OutSpec.Expect.MinGetUpAttempts },
			{ TEXT("grab_events"), &OutSpec.Expect.GrabEvents },
			{ TEXT("effector_shape_changes"), &OutSpec.Expect.EffectorShapeChanges },
			{ TEXT("effector_grips_on_body"), &OutSpec.Expect.EffectorGripsOnBody },
			{ TEXT("effector_grabs"), &OutSpec.Expect.EffectorGrabs },
			{ TEXT("effector_strikes"), &OutSpec.Expect.EffectorStrikes },
			{ TEXT("effector_grab_slips"), &OutSpec.Expect.EffectorGrabSlips },
			{ TEXT("max_grab_stretch_cm"), &OutSpec.Expect.MaxGrabStretchCm },
			{ TEXT("min_grab_frames"), &OutSpec.Expect.MinGrabFrames },
			{ TEXT("effector_grab_overloads"), &OutSpec.Expect.EffectorGrabOverloads },
			{ TEXT("effector_handle_grabs"), &OutSpec.Expect.EffectorHandleGrabs },
			{ TEXT("face_asks_taken"), &OutSpec.Expect.FaceAsksTaken },
			{ TEXT("face_asks_refused"), &OutSpec.Expect.FaceAsksRefused },
			{ TEXT("max_grab_force_n"), &OutSpec.Expect.MaxGrabForceN },
			{ TEXT("min_pelvis_anchor_shift_cm"), &OutSpec.Expect.MinPelvisAnchorShiftCm } };

		// AQ-5: the old keys that are bounds on one figure of the result, read as measures of its path (the check keeps the key's name).
		struct FAlias
		{
			const TCHAR* Key;
			const TCHAR* Path;
			/** 0 a least value, 1 a most, 2 the value itself. */
			int32 Bound;
		};
		static const FAlias Aliases[] = {
			{ TEXT("rest_within_s"), TEXT("metrics.time_to_rest_s"), 1 },
			{ TEXT("max_joint_stretch_cm"), TEXT("metrics.max_joint_stretch_cm"), 1 },
			{ TEXT("max_pelvis_drift_cm"), TEXT("metrics.max_pelvis_drift_cm"), 1 },
			{ TEXT("min_pelvis_drift_cm"), TEXT("metrics.max_pelvis_drift_cm"), 0 },
			{ TEXT("min_held_pelvis_travel_cm"), TEXT("metrics.max_held_pelvis_travel_cm"), 0 },
			{ TEXT("min_head_height_cm"), TEXT("metrics.min_head_height_cm"), 0 },
			{ TEXT("max_settled_speed_mps"), TEXT("metrics.max_settled_speed_mps"), 1 },
			{ TEXT("max_settled_angular_speed_rads"), TEXT("metrics.max_settled_angular_speed_rads"), 1 },
			{ TEXT("min_settled_angular_speed_rads"), TEXT("metrics.max_settled_angular_speed_rads"), 0 },
			{ TEXT("min_settled_head_travel_cm"), TEXT("metrics.settled_head_travel_cm"), 0 },
			{ TEXT("max_joint_speed_rads"), TEXT("metrics.max_joint_speed_rads"), 1 },
			{ TEXT("max_joint_limit_violation_deg"), TEXT("metrics.max_joint_limit_violation_deg"), 1 },
			{ TEXT("max_effector_penetration_cm"), TEXT("effectors.max_penetration_cm"), 1 },
			{ TEXT("min_effector_impulse_ns"), TEXT("effectors.contact_impulse_ns"), 0 },
			{ TEXT("max_effector_impulse_ns"), TEXT("effectors.contact_impulse_ns"), 1 },
			{ TEXT("max_effector_force_n"), TEXT("effectors.max_contact_force_n"), 1 },
			{ TEXT("min_felt_impulse_ns"), TEXT("control.contact_impulse_ns"), 0 },
			{ TEXT("max_energy_gain_j"), TEXT("energy.max_gain_j"), 1 },
			{ TEXT("max_body_penetration_cm"), TEXT("penetration.max_world_cm"), 1 },
			{ TEXT("max_self_penetration_cm"), TEXT("penetration.max_self_cm"), 1 },
			{ TEXT("max_stance_error_cm"), TEXT("control.stance_error_cm"), 1 },
			{ TEXT("max_steps"), TEXT("control.step_count"), 1 },
			{ TEXT("min_steps"), TEXT("control.step_count"), 0 },
			{ TEXT("min_lean_cm"), TEXT("control.balance.lean_max_cm"), 0 },
			{ TEXT("min_feet_travel_cm"), TEXT("control.stance.feet_travel_cm"), 0 },
			{ TEXT("max_feet_travel_cm"), TEXT("control.stance.feet_travel_cm"), 1 },
			{ TEXT("max_feet_apart_error_cm"), TEXT("control.stance.feet_apart_error_cm"), 1 },
			{ TEXT("double_overs"), TEXT("control.double_overs"), 2 },
			{ TEXT("knockdowns"), TEXT("control.knockdowns"), 2 },
			{ TEXT("hit_events"), TEXT("control.hit_events"), 2 },
		};
		const auto AddAlias = [&OutSpec](const FString& Key, const TCHAR* Path) -> FScenarioExpect::FMeasure&
		{
			FScenarioExpect::FMeasure& Measure = OutSpec.Expect.Measures.AddDefaulted_GetRef();
			Measure.Path = Path;
			Measure.CheckName = Key;
			Measure.bScalarLimit = true;
			return Measure;
		};
		// Every key must be a known expectation with a numeric value: a misspelt one would otherwise
		// never be checked and the scenario would pass for the wrong reason.
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Entry : (*Expect)->Values)
		{
			if (Entry.Key == TEXT("fell"))
			{
				// Checked by type: the JSON reader would take a number for a boolean.
				if (!Entry.Value.IsValid() || Entry.Value->Type != EJson::Boolean)
				{
					OutError = TEXT("'expect.fell' must be true or false");
					return false;
				}
				AddAlias(Entry.Key, TEXT("metrics.fell")).Equals = Entry.Value->AsBool();
				continue;
			}

			if (Entry.Key == TEXT("measures"))
			{
				// Bounds on figures of the result, each by its path: min, max, or what it has to equal.
				const TSharedPtr<FJsonObject>* Measures = nullptr;
				if (!Entry.Value.IsValid() || !Entry.Value->TryGetObject(Measures))
				{
					OutError = TEXT("'expect.measures' must be an object of paths");
					return false;
				}
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Each : (*Measures)->Values)
				{
					FScenarioExpect::FMeasure& Measure = OutSpec.Expect.Measures.AddDefaulted_GetRef();
					Measure.Path = Each.Key;
					const TSharedPtr<FJsonObject>* Bounds = nullptr;
					bool bValid = Each.Value.IsValid() && Each.Value->TryGetObject(Bounds) && (*Bounds)->Values.Num() > 0;
					if (bValid)
					{
						for (const TPair<FString, TSharedPtr<FJsonValue>>& Bound : (*Bounds)->Values)
						{
							const EJson Kind = Bound.Value.IsValid() ? Bound.Value->Type : EJson::None;
							if (Bound.Key == TEXT("min") && Kind == EJson::Number)
							{
								Measure.Min = Bound.Value->AsNumber();
							}
							else if (Bound.Key == TEXT("max") && Kind == EJson::Number)
							{
								Measure.Max = Bound.Value->AsNumber();
							}
							else if (Bound.Key == TEXT("equals") && Kind == EJson::Boolean)
							{
								Measure.Equals = Bound.Value->AsBool();
							}
							else if (Bound.Key == TEXT("equals") && Kind == EJson::String)
							{
								Measure.EqualsText = Bound.Value->AsString();
							}
							else if (Bound.Key == TEXT("equals") && Kind == EJson::Null)
							{
								Measure.bNull = true;
							}
							else
							{
								bValid = false;
							}
						}
					}
					// A bound and an exact value at once: one of the two would never be checked. And a path needs a name in it.
					bValid &= !((Measure.Min.IsSet() || Measure.Max.IsSet()) && (Measure.Equals.IsSet() || Measure.EqualsText.IsSet() || Measure.bNull));
					TArray<FString> Parts;
					bValid &= Measure.Path.ParseIntoArray(Parts, TEXT(".")) > 0;
					if (!bValid)
					{
						OutError = FString::Printf(TEXT("'expect.measures.%s' must have 'min' and 'max' (numbers) or 'equals' (true, false, a text or null)"), *Each.Key);
						return false;
					}
				}
				continue;
			}

			if (Entry.Key == TEXT("end_state") || Entry.Key == TEXT("state_sequence"))
			{
				// Each name must be a state of the body; a misspelt one could never be reached.
				FString Text;
				TArray<FString> Names;
				if (Entry.Value.IsValid() && Entry.Value->Type == EJson::String)
				{
					Text = Entry.Value->AsString();
					Text.ParseIntoArray(Names, TEXT(">"), /*bCullEmpty*/ false);
				}
				bool bValid = Names.Num() > 0 && (Entry.Key == TEXT("state_sequence") || Names.Num() == 1);
				for (const FString& Name : Names)
				{
					bValid &= Name == TEXT("standing") || Name == TEXT("flinch") || Name == TEXT("stagger") || Name == TEXT("falling") || Name == TEXT("lying") ||
						Name == TEXT("get_up");
				}
				if (!bValid)
				{
					OutError = FString::Printf(TEXT("'expect.%s' must be %s of standing, flinch, stagger, falling, lying, get_up"), *Entry.Key,
						Entry.Key == TEXT("end_state") ? TEXT("one") : TEXT("a '>'-separated list"));
					return false;
				}
				AddAlias(Entry.Key, Entry.Key == TEXT("end_state") ? TEXT("control.end_state") : TEXT("control.state_sequence")).EqualsText = Text;
				continue;
			}

			double Value = 0.0;
			bool bKnown = false;
			for (const FAlias& Alias : Aliases)
			{
				if (Entry.Key == Alias.Key)
				{
					bKnown = true;
					if (!Entry.Value.IsValid() || Entry.Value->Type != EJson::Number || !Entry.Value->TryGetNumber(Value))
					{
						OutError = FString::Printf(TEXT("'expect.%s' must be a number"), *Entry.Key);
						return false;
					}
					FScenarioExpect::FMeasure& Measure = AddAlias(Alias.Key, Alias.Path);
					(Alias.Bound == 1 ? Measure.Max : Measure.Min) = Value;
					if (Alias.Bound == 2)
					{
						Measure.Max = Value;
					}
				}
			}
			for (const TPair<const TCHAR*, TOptional<double>*>& Field : Fields)
			{
				if (Entry.Key == Field.Key)
				{
					bKnown = true;
					if (!Entry.Value.IsValid() || Entry.Value->Type != EJson::Number || !Entry.Value->TryGetNumber(Value))
					{
						OutError = FString::Printf(TEXT("'expect.%s' must be a number"), *Entry.Key);
						return false;
					}
					*Field.Value = Value;
				}
			}
			if (!bKnown)
			{
				OutError = FString::Printf(TEXT("'expect.%s' is not a known expectation"), *Entry.Key);
				return false;
			}
		}
	}

	return true;
}

FQuat FScenarioSpec::LaidRotation() const
{
	// In the body's own spawn frame (facing +y, up +z, its right toward -x): a quarter turn about x puts the head toward -y and the
	// face up; a turn about the head's direction then rolls it, +90 onto its right side. Taken into the world by the spawn's turn.
	const FQuat OnBack(FVector::XAxisVector, UE_DOUBLE_HALF_PI);
	const FQuat AboutLength(-FVector::YAxisVector, FMath::DegreesToRadians(LaidTurnDeg));
	const FQuat Spawn = SpawnRotation.Quaternion();
	return Spawn * (AboutLength * OnBack) * Spawn.Inverse();
}

bool FScenarioSpec::FromString(const FString& Text, FScenarioSpec& OutSpec, FString& OutError)
{
	TSharedPtr<FJsonObject> Json;
	return SandboxJson::ParseObject(Text, Json, OutError) && FromJson(Json, OutSpec, OutError);
}

FString FScenarioSpec::ResolveFile(const FString& Argument)
{
	FString File = Argument;
	if (FPaths::GetExtension(File).IsEmpty())
	{
		File = FPaths::Combine(TEXT("Scenarios"), File + TEXT(".json"));
	}
	if (FPaths::IsRelative(File))
	{
		File = FPaths::Combine(FPaths::ProjectDir(), File);
	}
	return FPaths::ConvertRelativePathToFull(File);
}

bool FScenarioSpec::LoadFile(const FString& FilePath, FScenarioSpec& OutSpec, FString& OutError)
{
	TSharedPtr<FJsonObject> Json;
	if (!SandboxJson::LoadObject(FilePath, Json, OutError))
	{
		return false;
	}
	if (!FromJson(Json, OutSpec, OutError))
	{
		OutError = FString::Printf(TEXT("%s (in '%s')"), *OutError, *FilePath);
		return false;
	}
	return true;
}

bool FScenarioSpec::AddRoomProps(FString& OutError)
{
	if (MapPath.IsEmpty())
	{
		return true;
	}
	const FString Dir = FPaths::Combine(FPaths::ProjectDir(), TEXT("Specs"), TEXT("rooms"));
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *FPaths::Combine(Dir, TEXT("*.json")), true, false);
	Files.Sort();
	for (const FString& File : Files)
	{
		const FString Path = FPaths::Combine(Dir, File);
		FString Text;
		TSharedPtr<FJsonObject> Room;
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Room) || !Room.IsValid())
		{
			OutError = FString::Printf(TEXT("the room spec '%s' cannot be read"), *Path);
			return false;
		}
		FString Output;
		const TArray<TSharedPtr<FJsonValue>>* Furniture = nullptr;
		if (!Room->TryGetStringField(TEXT("output"), Output) || Output != MapPath || !Room->TryGetArrayField(TEXT("furniture"), Furniture))
		{
			continue;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Furniture)
		{
			const TSharedPtr<FJsonObject>* Piece = nullptr;
			double MassKg = 0.0;
			FString PieceName;
			if (!Value.IsValid() || !Value->TryGetObject(Piece) || !(*Piece)->TryGetNumberField(TEXT("mass_kg"), MassKg) || !(*Piece)->TryGetStringField(TEXT("name"), PieceName))
			{
				continue; // A static piece: it is part of the map.
			}
			FScenarioProp Prop;
			Prop.Name = FName(*PieceName);
			Prop.MassKg = MassKg;
			double YawDeg = 0.0;
			(*Piece)->TryGetNumberField(TEXT("yaw_deg"), YawDeg);
			Prop.Rotation = FRotator(0.0, YawDeg, 0.0);
			const TArray<TSharedPtr<FJsonValue>>* Boxes = nullptr;
			bool bGood = SandboxJson::TryGetVector(*Piece, TEXT("location_cm"), Prop.LocationCm) && (*Piece)->TryGetArrayField(TEXT("boxes"), Boxes) && Boxes->Num() > 0;
			for (int32 Index = 0; bGood && Index < Boxes->Num(); ++Index)
			{
				const TSharedPtr<FJsonObject>* Box = nullptr;
				FScenarioPropBox& Out = Prop.Boxes.AddDefaulted_GetRef();
				bGood = (*Boxes)[Index].IsValid() && (*Boxes)[Index]->TryGetObject(Box) && SandboxJson::TryGetVector(*Box, TEXT("center_cm"), Out.CenterCm) &&
					SandboxJson::TryGetVector(*Box, TEXT("size_cm"), Out.SizeCm) && Out.SizeCm.GetMin() >= 1.0;
			}
			if (!bGood)
			{
				OutError = FString::Printf(TEXT("%s: the piece '%s' has mass but no usable 'location_cm' and 'boxes'"), *Path, *PieceName);
				return false;
			}
			const bool bOwn = Props.ContainsByPredicate([&Prop](const FScenarioProp& Each) { return Each.Name == Prop.Name; });
			if (!bOwn)
			{
				Props.Add(Prop);
			}
		}
	}
	return true;
}
