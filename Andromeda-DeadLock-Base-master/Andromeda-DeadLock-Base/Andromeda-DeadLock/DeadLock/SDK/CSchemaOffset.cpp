#include "CSchemaOffset.hpp"

#include <DeadLock/SDK/SDK.hpp>
#include <DeadLock/SDK/Interface/CShemaSystemSDK.hpp>

#include <vector>
#include <array>

static CShcemaOffset g_CShcemaOffset{};

auto CShcemaOffset::Init() -> void
{
	std::vector<CSchemaSystemTypeScope*> m_ScopeList;

	m_ScopeList.push_back( SDK::Interfaces::SchemaSystem()->GlobalTypeScope() );

	CSchemaSystemTypeScope* m_pCurrentScope = SDK::Interfaces::SchemaSystem()->GetAllTypeScope()[0];

	for ( auto idx = 0; idx < SDK::Interfaces::SchemaSystem()->GetAllTypeScopeSize(); idx++ )
	{
		m_pCurrentScope = SDK::Interfaces::SchemaSystem()->GetAllTypeScope()[idx];

		if ( m_pCurrentScope )
		{
			m_ScopeList.push_back( m_pCurrentScope );
		}
	}

	// Open dump file
	FILE* pFile = nullptr;
	fopen_s( &pFile , "schema_dump.txt" , "w" );

	if ( !pFile )
	{
		DEV_LOG( "[error] Failed to open schema_dump.txt\n" );
		return;
	}

	fprintf( pFile , "// Andromeda DeadLock Schema Dump\n\n" );

	for ( auto& Scope : m_ScopeList )
	{
		auto pClassContainer = Scope->GetClassContainer();

		if ( pClassContainer )
		{
			int BlockIndex = 0;

			for ( auto& SchemaBlock : pClassContainer->GetBlockContainers() )
			{
				for ( auto Block = SchemaBlock.GetFirstBlock(); Block && BlockIndex < pClassContainer->GetNumSchema(); Block = Block->Next() , BlockIndex++ )
				{
					auto pBinding = Block->GetBinding();

					if ( !pBinding )
						continue;

					auto pBaseClass = pBinding->m_baseClass();

					if ( pBaseClass )
					{
						auto pBaseClassInfo = pBaseClass->m_classInfo();

						if ( pBaseClassInfo )
						{
							fprintf( pFile , "class %s : public %s // %s\n{\n" , pBinding->m_bindingName() , pBaseClassInfo->m_bindingName() , pBinding->m_dllName() );
						}
					}
					else
					{
						fprintf( pFile , "class %s // %s\n{\n" , pBinding->m_bindingName() , pBinding->m_dllName() );
					}
					
					for ( auto idx = 0; idx < pBinding->m_DataArraySize(); idx++ )
					{
						auto pClassData = &pBinding->m_DataArray()[idx];

						if ( pClassData->FieldName && pClassData->FieldType )
						{
							fprintf( pFile , "\t%s %s; // 0x%04X\n" , 
									 pClassData->FieldType->szTypeName , pClassData->FieldName , pClassData->FieldOffset );

							m_SchemaData[pBinding->m_bindingName()][pClassData->FieldName].m_ClassName = pBinding->m_bindingName();
							m_SchemaData[pBinding->m_bindingName()][pClassData->FieldName].m_PropertyName = pClassData->FieldName;
							m_SchemaData[pBinding->m_bindingName()][pClassData->FieldName].m_Offset = pClassData->FieldOffset;
						}
					}

					fprintf( pFile , "};\n\n" );
				}
			}
		}

		auto pEnumContainer = Scope->GetEnumContainer();

		if ( pEnumContainer )
		{
			int BlockIndex = 0;

			for ( auto& schema_block : pEnumContainer->GetBlockContainers() )
			{
				for ( auto Block = schema_block.GetFirstBlock(); Block && BlockIndex < pEnumContainer->GetNumSchema(); Block = Block->Next() , ++BlockIndex )
				{
					auto pBinding = Block->GetBinding();

					if ( !pBinding )
						continue;

					fprintf( pFile , "enum %s : %s\n{\n" , pBinding->m_bindingName() , pBinding->GenerateTypeStorage());

					for ( auto idx = 0; idx < pBinding->m_Size(); idx++ )
					{
						auto enum_data = pBinding->m_DataArray()[idx];

						if ( enum_data.FieldName )
						{
							switch ( pBinding->m_TypeSize() )
							{
								case 1:
									fprintf( pFile , "\t%s = 0x%02X ,\n" , enum_data.FieldName , (uint32_t)enum_data.FieldData );
									break;
								case 2:
									fprintf( pFile , "\t%s = 0x%04X ,\n" , enum_data.FieldName , (uint32_t)enum_data.FieldData );
									break;
								case 4:
									fprintf( pFile , "\t%s = 0x%08X ,\n" , enum_data.FieldName , (uint32_t)enum_data.FieldData );
									break;
								case 8:
									fprintf( pFile , "\t%s = 0x%p ,\n" , enum_data.FieldName , (void*)enum_data.FieldData );
									break;
								default:
									break;
							}
						}
					}

					fprintf( pFile , "};\n\n" );

				}
			}
		}
	}

	if ( pFile )
		fclose( pFile );
}

auto CShcemaOffset::GetOffset( std::string ClassName , std::string PropertyName ) -> uint32_t
{
	return m_SchemaData[ClassName][PropertyName].m_Offset;
}

auto GetSchemaOffset() -> CShcemaOffset*
{
	return &g_CShcemaOffset;
}
