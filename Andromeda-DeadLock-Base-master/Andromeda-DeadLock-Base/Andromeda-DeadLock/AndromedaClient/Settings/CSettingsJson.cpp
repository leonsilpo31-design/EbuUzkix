#include "CSettingsJson.hpp"
#include "DllLauncher.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

#include <AndromedaClient/Settings/Settings.hpp>

static CSettingsJson g_CSettingsJson{};

auto CSettingsJson::LoadConfig( const std::string& JsonFile ) -> void
{
	DEV_LOG( "[debug] CSettingsJson::LoadConfig: Entry - %s\n", JsonFile.c_str() );
	std::scoped_lock lock( m_Lock );

	auto ConfigLoadedIndex = 0u;
	const auto ConfigFilePath = GetDllDir() + JsonFile;
	DEV_LOG( "[debug] CSettingsJson::LoadConfig: Path resolved to %s\n", ConfigFilePath.c_str() );

	for ( const auto& Config : m_vecConfigList )
	{
		if ( Config == JsonFile )
		{
			m_nConfigLoadedIndex = ConfigLoadedIndex;
			break;
		}

		ConfigLoadedIndex++;
	}

	std::ifstream ConfigFile( ConfigFilePath );

	if ( !ConfigFile.is_open() )
	{
		DEV_LOG( "[warning] LoadConfig: File not found: %s. Creating default.\n", ConfigFilePath.c_str() );
		SaveConfig( JsonFile );
		UpdateConfigList();
		return;
	}

	std::stringstream buffer;
	buffer << ConfigFile.rdbuf();
	std::string content = buffer.str();
	ConfigFile.close();

	DEV_LOG( "[debug] CSettingsJson::LoadConfig: File read. Size: %zu\n", content.size() );

	// Check if content is effectively empty (only whitespace)
	if ( content.find_first_not_of( " \t\n\r" ) == std::string::npos )
	{
		DEV_LOG( "[warning] LoadConfig: File is empty or invalid: %s. Resetting to default.\n", ConfigFilePath.c_str() );
		SaveConfig( JsonFile );
		UpdateConfigList();
		return;
	}

	rapidjson::Document DocumentConfig;
	DEV_LOG( "[debug] CSettingsJson::LoadConfig: Parse starting...\n" );
	DocumentConfig.Parse( content.c_str() );
	DEV_LOG( "[debug] CSettingsJson::LoadConfig: Parse finished.\n" );

	if ( !DocumentConfig.HasParseError() )
	{
		if ( DocumentConfig.HasMember( XorStr( "Settings" ) ) )
		{
			const auto& Settings = DocumentConfig[XorStr( "Settings" )];

			if ( Settings.HasMember( XorStr( "Visual" ) ) )
			{
				const auto& SettingsVisual = Settings[XorStr( "Visual" )];
				
				if ( !SettingsVisual.IsNull() )
				{
					GetBoolJson( SettingsVisual , XorStr( "Active" ) , Settings::Visual::Active );
					GetBoolJson( SettingsVisual , XorStr( "SkeletonEsp" ) , Settings::Visual::SkeletonEsp );
					GetBoolJson( SettingsVisual , XorStr( "BoxEsp" ) , Settings::Visual::BoxEsp );
					GetBoolJson( SettingsVisual , XorStr( "HealthEsp" ) , Settings::Visual::HealthEsp );
					GetBoolJson( SettingsVisual , XorStr( "SoundStepEsp" ) , Settings::Visual::SoundStepEsp );
				}
			}

			if ( Settings.HasMember( XorStr( "Misc" ) ) )
			{
				const auto& SettingsMisc = Settings[XorStr( "Misc" )];

				if ( !SettingsMisc.IsNull() )
				{
					GetIntJson( SettingsMisc , XorStr( "MenuAlpha" ) , Settings::Misc::MenuAlpha , 100 , 255 );
					GetIntJson( SettingsMisc , XorStr( "MenuStyle" ) , Settings::Misc::MenuStyle , 0 , 2 );
					GetBoolJson( SettingsMisc , XorStr( "MenuSounds" ) , Settings::Misc::MenuSounds );
				}
			}

			if ( Settings.HasMember( XorStr( "Colors" ) ) )
			{
				const auto& SettingsColors = Settings[XorStr( "Colors" )];

				if ( !SettingsColors.IsNull() )
				{
					if ( SettingsColors.HasMember( XorStr( "Visual" ) ) )
					{
						const auto& SettingsColorsVisual = SettingsColors[XorStr( "Visual" )];

						if ( !SettingsColorsVisual.IsNull() )
						{
							GetColorJson( SettingsColorsVisual , XorStr( "SoundStepEsp" ) , Settings::Colors::Visual::SoundStepEsp );
						}
					}
				}
			}
		}
	}
	else
	{
		DEV_LOG( "[error] LoadConfig: %s -> Parse Error: %s (%i). Resetting file.\n" , ConfigFilePath.c_str() , rapidjson::GetParseError_En( DocumentConfig.GetParseError() ) , DocumentConfig.GetErrorOffset() );
		SaveConfig( JsonFile );
		UpdateConfigList();
	}

	DocumentConfig.Clear();
	DEV_LOG( "[debug] CSettingsJson::LoadConfig: Completed successfully.\n" );
}

auto CSettingsJson::SaveConfig( const std::string& JsonFile ) -> void
{
	std::scoped_lock lock( m_Lock );

	const auto ConfigFilePath = GetDllDir() + JsonFile;

	std::ofstream ConfigFile( ConfigFilePath );

	rapidjson::OStreamWrapper StreamWrapper( ConfigFile );
	rapidjson::PrettyWriter<rapidjson::OStreamWrapper> ConfigWriter( StreamWrapper );

	ConfigWriter.SetIndent( '\t' , 1 );
	ConfigWriter.SetFormatOptions( rapidjson::PrettyFormatOptions::kFormatSingleLineArray );
	ConfigWriter.SetMaxDecimalPlaces( 2 );

	ConfigWriter.StartObject();
	{
		ConfigWriter.String( XorStr( "Settings" ) );
		{
			ConfigWriter.StartObject();
			{
				ConfigWriter.String( XorStr( "Visual" ) );
				{
					ConfigWriter.StartObject();
					{
						AddBoolJson( ConfigWriter , XorStr( "Active" ) , Settings::Visual::Active );
						AddBoolJson( ConfigWriter , XorStr( "SkeletonEsp" ) , Settings::Visual::SkeletonEsp );
						AddBoolJson( ConfigWriter , XorStr( "BoxEsp" ) , Settings::Visual::BoxEsp );
						AddBoolJson( ConfigWriter , XorStr( "HealthEsp" ) , Settings::Visual::HealthEsp );
						AddBoolJson( ConfigWriter , XorStr( "SoundStepEsp" ) , Settings::Visual::SoundStepEsp );
					}
					ConfigWriter.EndObject();
				}

				ConfigWriter.String( XorStr( "Misc" ) );
				{
					ConfigWriter.StartObject();
					{
						AddIntJson( ConfigWriter , XorStr( "MenuAlpha" ) , Settings::Misc::MenuAlpha );
						AddIntJson( ConfigWriter , XorStr( "MenuStyle" ) , Settings::Misc::MenuStyle );
						AddBoolJson( ConfigWriter , XorStr( "MenuSounds" ) , Settings::Misc::MenuSounds );
					}
					ConfigWriter.EndObject();
				}

				ConfigWriter.String( XorStr( "Colors" ) );
				{
					ConfigWriter.StartObject();
					{
						ConfigWriter.String( XorStr( "Visual" ) );
						{
							ConfigWriter.StartObject();
							{
								AddColorJson( ConfigWriter , XorStr( "SoundStepEsp" ) , Settings::Colors::Visual::SoundStepEsp );
							}
							ConfigWriter.EndObject();
						}
					}
					ConfigWriter.EndObject();
				}

			}
			ConfigWriter.EndObject();
		}
	}
	ConfigWriter.EndObject();

	ConfigFile.close();
}

auto CSettingsJson::DeleteConfig( const std::string& JsonFile ) -> void
{
	std::scoped_lock lock( m_Lock );

	const auto ConfigFilePath = GetDllDir() + JsonFile;

	DeleteFileA( ConfigFilePath.c_str() );
}

auto CSettingsJson::UpdateConfigList() -> void
{
	DEV_LOG( "[debug] CSettingsJson::UpdateConfigList: checking directory %s\n", GetDllDir().c_str() );
	std::scoped_lock lock( m_Lock );

	m_vecConfigList.clear();

	for ( const auto& Entry : std::filesystem::directory_iterator( GetDllDir().c_str() ) )
	{
		// DEV_LOG( "[debug] CSettingsJson::UpdateConfigList: Found entry %ls\n", Entry.path().c_str() );
		if ( Entry.is_regular_file() )
		{
			if ( Entry.path().extension().string() == XorStr( ".json" ) )
			{
				auto filename = Entry.path().filename().string();
				DEV_LOG( "[debug] CSettingsJson::UpdateConfigList: Adding config %s\n", filename.c_str() );
				m_vecConfigList.emplace_back( filename );
			}
		}
	}
	DEV_LOG( "[debug] CSettingsJson::UpdateConfigList: Done. Found %zu configs.\n", m_vecConfigList.size() );
}

auto CSettingsJson::GetIntJson( const rapidjson::Value& JsonValue , const char* Name , int& Output , const int Min , const int Max ) -> void
{
	if ( !JsonValue.IsNull() && JsonValue.HasMember( Name ) )
	{
		auto& Value = JsonValue[Name];

		if ( !Value.IsNull() && Value.IsInt() )
		{
			const auto IntValue = Value.GetInt();

			if ( IntValue < Min )
				Output = Min;
			else if ( IntValue > Max )
				Output = Max;
			else
				Output = IntValue;
		}
	}
}

auto CSettingsJson::GetBoolJson( const rapidjson::Value& JsonValue , const char* Name , bool& Output ) -> void
{
	if ( !JsonValue.IsNull() && JsonValue.HasMember( Name ) )
	{
		auto& Value = JsonValue[Name];

		if ( !Value.IsNull() && Value.IsBool() )
			Output = Value.GetBool();
	}
}

auto CSettingsJson::GetFloatJson( const rapidjson::Value& JsonValue , const char* Name , float& Output , const float Min , const float Max ) -> void
{
	if ( !JsonValue.IsNull() && JsonValue.HasMember( Name ) )
	{
		auto& Value = JsonValue[Name];

		if ( !Value.IsNull() && Value.IsFloat() )
		{
			Output = std::clamp( Value.GetFloat() , Min , Max );
		}
	}
}

auto CSettingsJson::GetColorJson( const rapidjson::Value& JsonValue , const char* Name , float* Output ) -> void
{
	if ( !JsonValue.IsNull() && JsonValue.HasMember( Name ) )
	{
		auto& Value = JsonValue[Name];

		if ( !Value.IsNull() && Value.IsArray() && Value.GetArray().Size() == 3 )
		{
			Output[0] = Value.GetArray()[0].GetFloat();
			Output[1] = Value.GetArray()[1].GetFloat();
			Output[2] = Value.GetArray()[2].GetFloat();

			Output[0] = std::clamp( Output[0] , 0.f , 1.f );
			Output[1] = std::clamp( Output[1] , 0.f , 1.f );
			Output[2] = std::clamp( Output[2] , 0.f , 1.f );
		}
	}
}

auto CSettingsJson::AddIntJson( rapidjson::PrettyWriter<rapidjson::OStreamWrapper>& Writer , const char* Name , int& Output ) -> void
{
	Writer.String( Name );
	Writer.Int( Output );
}

auto CSettingsJson::AddUInt64Json( rapidjson::PrettyWriter<rapidjson::OStreamWrapper>& Writer , const char* Name , uint64_t& Output ) -> void
{
	Writer.String( Name );
	Writer.Uint64( Output );
}

auto CSettingsJson::AddBoolJson( rapidjson::PrettyWriter<rapidjson::OStreamWrapper>& Writer , const char* Name , bool& Output ) -> void
{
	Writer.String( Name );
	Writer.Bool( Output );
}

auto CSettingsJson::AddStringJson( rapidjson::PrettyWriter<rapidjson::OStreamWrapper>& Writer , const char* Name , std::string& Output ) -> void
{
	Writer.String( Name );
	Writer.String( Output.c_str() );
}

auto CSettingsJson::AddFloatJson( rapidjson::PrettyWriter<rapidjson::OStreamWrapper>& Writer , const char* Name , float& Output ) -> void
{
	Writer.String( Name );
	Writer.Double( static_cast<double>( Output ) );
}

auto CSettingsJson::AddColorJson( rapidjson::PrettyWriter<rapidjson::OStreamWrapper>& Writer , const char* Name , float* Output ) -> void
{
	Writer.String( Name );
	Writer.StartArray();

	Writer.Double( static_cast<double>( Output[0] ) );
	Writer.Double( static_cast<double>( Output[1] ) );
	Writer.Double( static_cast<double>( Output[2] ) );

	Writer.EndArray();
}

auto GetSettingsJson() -> CSettingsJson*
{
	return &g_CSettingsJson;
}
