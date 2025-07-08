#include "pch.h"
#include "CSP_Group.h"


CSP_Group::CSP_Group()
{
	m_name = new char[20000];
	sprintf_s(m_name, 1000, "GROUP_0");
	m_tmpString = m_name + 1000;
	*m_tmpString = 0;
	m_maxCount = 10;
	m_maxCountLimit = 0;
	m_pCalc = NULL;
	InitializeCriticalSection(&m_cs);


	m_Array = new CSpParticle * [m_maxCount];
	ZeroMemory(m_Array,  sizeof(CSpParticle *) * m_maxCount);

	int nRelations = m_maxCount * m_maxCount;

	m_Relations = new SPRelation [nRelations + nRelations];
	ZeroMemory(m_Relations,  sizeof(SPRelation) * nRelations * 2);
	m_CurentRelations = m_Relations;
	m_NextRelations = m_Relations + nRelations;


	m_Count = 0;
	m_CurTime = 0.0;
}
CSP_Group::~CSP_Group()
{
	if (m_Relations)
	{
		delete [] m_Relations;
		m_Relations = NULL;
	}

	if (m_Array)
	{
		for (int i = 0; i < m_Count; i++) 
			if (m_Array[i])
			{
				delete m_Array[i]; 
				m_Array[i] = NULL; 
			}
		delete[] m_Array;
	}

	delete[] m_name;
	m_Array = NULL;

	DeleteCriticalSection(&m_cs);
}

void CSP_Group::Reset()
{
	if (m_Array)
	{
		for (int i = 0; i < m_Count; i++)
			if (m_Array[i])
			{
				delete m_Array[i];
				m_Array[i] = NULL;
			}
	}

	m_Count = 0;
	m_CurTime = 0.0;
}

void CSP_Group::Clear()
{
	if (m_Array)
	{
		for (int i = 0; i < m_Count; i++)
			if (m_Array[i])
				m_Array[i]->Clear();
	}

	m_CurTime = 0.0;
}



int CSP_Group::AddSpParticle(int in_flags, const SData *in_Ptr, int in_Count, SP_Calc* pCalc)
{
	int ret = m_Count;
	if (m_Array && in_Ptr)
	{
		if (m_Count + in_Count > m_maxCount && m_maxCount < SPG_MAX_COUNT)
		{
			int newCount = m_maxCount + in_Count;
			if (newCount > SPG_MAX_COUNT) newCount = SPG_MAX_COUNT;

			CSpParticle ** tmp = new CSpParticle* [newCount];
			CopyMemory(tmp, m_Array, m_maxCount * sizeof(CSpParticle*));
			delete[] m_Array;
			m_Array = tmp;
			m_maxCount = newCount;
		}

		while (in_Count-- > 0 && m_Count < m_maxCount)
			if ((m_Array[m_Count] = new CSpParticle(m_pCalc)))
			{
				m_Array[m_Count]->m_pCalc = pCalc;
				m_Array[m_Count++]->SetParticleData(SP_DATA_ALL, in_Ptr);
				UpdateRelations(m_Count - 1);
			}

	}
	return m_Count - ret;
}

int CSP_Group::UpdateRelations(int in_Id)
{
	int ret = 0;

	if (m_Array && m_CurentRelations && m_Count > 1)
		for (int i = 0; i < m_Count; i++)
			for (int j = 0; j < m_Count; j++)
				if ((i != j) && (i == in_Id || j == in_Id || in_Id < 0))
				{
					SPRelation* curRel = m_CurentRelations + i + m_maxCount * j;

					SData* D1 = m_Array[i < j ? i : j]->GetCurData();
					int tmpRet = m_Array[i < j ? j : i] ->FindViewPoint(&(curRel->ViewPointData), D1, m_CurTime);

					if ((tmpRet & SP_STATE_ERROR_MINOR) == SP_STATE_ERROR_MAIN)
					{
						ret = SP_STATE_ERROR_MAIN;
					}
					else
					{
						ret++;

						curRel->RelativeSpeed = D1->Speed;
						curRel->RelativeSpeed.X -= curRel->ViewPointData.Speed.X;
						curRel->RelativeSpeed.Y -= curRel->ViewPointData.Speed.Y;
						curRel->RelativeSpeed.Z -= curRel->ViewPointData.Speed.Z;
						curRel->RelativeSpeedPwr2 = CSpParticle::Get3D_Pwr2(curRel->RelativeSpeed);


						curRel->Distance.X = D1->position.X - curRel->ViewPointData.position.X;
						curRel->Distance.Y = D1->position.Y - curRel->ViewPointData.position.Y;
						curRel->Distance.Z = D1->position.Z - curRel->ViewPointData.position.Z;

						curRel->DistancePwr2 = CSpParticle::Get3D_Pwr2(curRel->Distance);
						curRel->DistancePwr1 = sqrt(curRel->DistancePwr2);
						curRel->DistancePwr3 = curRel->DistancePwr1 * curRel->DistancePwr2;
					}
				}

	return ret;
}

int CSP_Group::RemoveSpParticle(int in_Idx)
{
	if (m_Array && in_Idx >= 0 && in_Idx < m_Count)
	{
		if (m_Array[in_Idx]) delete m_Array[in_Idx];
		int i, MoveCount = m_Count - in_Idx - 1;

		if (MoveCount)
		{
			CopyMemory(m_Array + in_Idx, m_Array + in_Idx + 1, MoveCount * sizeof(CSpParticle*));
			if (m_CurentRelations)
			{
				CopyMemory(m_CurentRelations + m_maxCount * in_Idx, m_CurentRelations + m_maxCount * (in_Idx + 1), sizeof(SPRelation) * m_maxCount * MoveCount);

				int tmpLen = (MoveCount) * sizeof(SPRelation);
				SPRelation* Pos = m_CurentRelations + in_Idx;

				for (i = 1; i < m_Count; i++, Pos += m_maxCount)
					CopyMemory(Pos, Pos + 1, tmpLen);

			}
		}

		if (m_CurentRelations)
		{
			int ZeroPos = m_Count - 1;
			ZeroMemory(m_CurentRelations + m_maxCount * ZeroPos, sizeof(SPRelation) * m_Count);

			for (int i = 1; i < m_Count; i++)
			{
				ZeroMemory(m_CurentRelations + ZeroPos, sizeof(SPRelation));
				ZeroPos += m_maxCount;
			}
		}

		m_Count--;
	}

	return m_Count;
}

CSpParticle* CSP_Group::GetItem(int in_Idx)
{
	CSpParticle* ret = NULL;

	if (m_Array && in_Idx >= 0 && in_Idx < m_Count)
		ret = m_Array[in_Idx];

	return ret;
}

int CSP_Group::SetParticleData(int in_Idx, int in_flags, const SData *in_Ptr)
{
	int ret = 0;
	if (m_Array && in_Idx >= 0 && in_Idx < m_Count && in_Ptr)
		ret = m_Array[in_Idx]->SetParticleData(in_flags,  in_Ptr);

	return ret;
}

double CSP_Group::GetCurTime()
{
	double ret = m_CurTime;
	if (m_Array && m_Count > 0 && m_Array[0])
		ret = m_Array[0]->GetCurTime();

	return ret;
}

int CSP_Group::GetMinMaxData(SData* out_Min, SData* out_Max, SData_SD* out_MinSD, SData_SD* out_MaxSD)
{
	int ret = SP_STATE_ERROR_MAIN;
	SData* pData;

	if (out_Min && out_Max && out_MinSD && out_MaxSD && m_Count && m_Array[0] && (pData = m_Array[0]->GetCurData()))
	{
		double* pDoubleMin, * pDoubleMax;
		*out_Min = *pData;
		*out_Max = *pData;

		for (int i = 1; i < m_Count; i++)
		{
			if (m_Array[i] && (pData = m_Array[i]->GetCurData()))
			{
				pDoubleMin = (double*)out_Min;
				pDoubleMax = (double*)out_Max;

				double* pCmp = (double*)pData;

				for (int j = 0; j < 13; j++, pDoubleMax++, pDoubleMin++, pCmp++)
				{
					double value = fabs(*pCmp);
					if (value > *pDoubleMax)  *pDoubleMax = value; 
					if (value < *pDoubleMin)  *pDoubleMin = value; 
				}
			}
		}

		double* pDoubleMinSD, * pDoubleMaxSD;
		pDoubleMinSD = (double*)out_MinSD;
		pDoubleMaxSD = (double*)out_MaxSD;

		for (int i = 0; i < 6; i++)
		{
			*(pDoubleMinSD++) = 1.0e30;
			*(pDoubleMaxSD++) = -1.0e30;
		}

		pDoubleMin = (double*)out_Min;
		pDoubleMax = (double*)out_Max;
		pDoubleMinSD = (double*)out_MinSD;
		pDoubleMaxSD = (double*)out_MaxSD;

		for (int j = 0; j < 4; j++, pDoubleMaxSD++, pDoubleMinSD++)
			for (int k = 0; k < 3; k++, pDoubleMax++, pDoubleMin++)
			{
				if (*pDoubleMax > *pDoubleMaxSD)  *pDoubleMaxSD = *pDoubleMax;
				if (*pDoubleMin < *pDoubleMinSD)  *pDoubleMinSD = *pDoubleMin;
			}
		if (*pDoubleMax > *pDoubleMaxSD)  *pDoubleMaxSD = *pDoubleMax;
		if (*pDoubleMin < *pDoubleMinSD)  *pDoubleMinSD = *pDoubleMin;

	}

	return ret;
}

int CSP_Group::GetMinMaxRelation(SMinMaxRelation* out_Min, SMinMaxRelation* out_Max)
{
	int ret = SP_STATE_ERROR_MAIN;

	if (out_Min && out_Max && m_Count > 1 && m_Array[0] && m_CurentRelations)
	{
		*out_Min = { 0 };
		*out_Max = { 0 };

		out_Min->Distance.MMValue = 1.0e30;
		out_Min->Speed.MMValue = 1.0e30;

		out_Max->Distance.MMValue = -1.0e30;
		out_Max->Speed.MMValue = -1.0e30;


		if (m_Array && m_CurentRelations && m_Count > 1)
		{
			for (int idx1 = 0; idx1 < m_Count; idx1++)
				for (int idx2 = 0; idx2 < m_Count; idx2++)
					if (idx1 != idx2)
					{
						SPRelation* curRel = m_CurentRelations + idx1 + m_maxCount * idx2;

						if (out_Min->Speed.MMValue > curRel->RelativeSpeedPwr2) { out_Min->Speed.MMValue = curRel->RelativeSpeedPwr2; out_Min->Speed.idxParticle1 = idx1; out_Min->Speed.idxParticle2 = idx2;}
						if (out_Min->Distance.MMValue > curRel->DistancePwr1) { out_Min->Distance.MMValue = curRel->DistancePwr1; out_Min->Distance.idxParticle1 = idx1; out_Min->Distance.idxParticle2 = idx2; }

						if (out_Max->Speed.MMValue < curRel->RelativeSpeedPwr2) { out_Max->Speed.MMValue = curRel->RelativeSpeedPwr2; out_Max->Speed.idxParticle1 = idx1; out_Max->Speed.idxParticle2 = idx2; }
						if (out_Max->Distance.MMValue < curRel->DistancePwr1) { out_Max->Distance.MMValue = curRel->DistancePwr1; out_Max->Distance.idxParticle1 = idx1; out_Max->Distance.idxParticle2 = idx2; }
					}

			out_Min->Speed.Part1 = *(m_Array[out_Min->Speed.idxParticle1]->GetCurData());
			out_Min->Speed.Part2 = *(m_Array[out_Min->Speed.idxParticle2]->GetCurData());
			out_Min->Speed.relation = m_CurentRelations[out_Min->Speed.idxParticle1 + m_maxCount * out_Min->Speed.idxParticle2];

			out_Max->Speed.Part1 = *(m_Array[out_Max->Speed.idxParticle1]->GetCurData());
			out_Max->Speed.Part2 = *(m_Array[out_Max->Speed.idxParticle2]->GetCurData());
			out_Max->Speed.relation = m_CurentRelations[out_Max->Speed.idxParticle1 + m_maxCount * out_Max->Speed.idxParticle2];

			out_Min->Distance.Part1 = *(m_Array[out_Min->Distance.idxParticle1]->GetCurData());
			out_Min->Distance.Part2 = *(m_Array[out_Min->Distance.idxParticle2]->GetCurData());
			out_Min->Distance.relation = m_CurentRelations[out_Min->Distance.idxParticle1 + m_maxCount * out_Min->Distance.idxParticle2];

			out_Max->Distance.Part1 = *(m_Array[out_Max->Distance.idxParticle1]->GetCurData());
			out_Max->Distance.Part2 = *(m_Array[out_Max->Distance.idxParticle2]->GetCurData());
			out_Max->Distance.relation = m_CurentRelations[out_Max->Distance.idxParticle1 + m_maxCount * out_Max->Distance.idxParticle2];
		}
	}

	return ret;
}

int CSP_Group::NextStep(double in_DeltaTime)
{
	int ret = SP_STATE_ERROR_MAIN;
	if (in_DeltaTime < m_pCalc->Time.MinStep) in_DeltaTime = m_pCalc->Time.MinStep;

	if (m_Array && m_Count > 1 && m_Array[0] && m_Array[1])
	{
		int doNext = 1;
		int ABS_CHANGE_LS_flag = -1;

		while (doNext > 0)
		{
			double m_NextTime = m_CurTime + in_DeltaTime;
			double KeyPoint = m_NextTime;

			for (int i = 0; i < m_Count && doNext > 0; i++)
				if (m_Array[i])
				{
					m_Array[i]->NewPoint_Begin(m_NextTime);
					SData* curData = m_Array[i]->GetCurData();
					SData* pNextData = &(m_Array[i]->m_NextData);

					//расчет новой позиции
					int tmpRet = m_Array[i]->GetDataByTime(pNextData, m_NextTime, &KeyPoint);
					pNextData->Dencity3D = { 0 };
					pNextData->DencityDeriv3D = { 0 };
					pNextData->Dencity = 0.0;

					if ((tmpRet & SP_STATE_ABS_CHANGE_LS) || (m_NextTime != KeyPoint &&  m_NextTime- KeyPoint > m_pCalc->Time.MinStep))
					{
						if (ABS_CHANGE_LS_flag == i)
						{
							i = m_Count;
						}
						else
						{
							doNext = -3;
							ABS_CHANGE_LS_flag = i;
						}
					}
				}

			for (int i = 0; i < m_Count && doNext > 0; i++)
				if (m_Array[i])
				{
					SData* curData = m_Array[i]->GetCurData();
					SData* pNextData = &(m_Array[i]->m_NextData);

					for (int j = 0; j < m_Count && doNext > 0; j++)
						if (i != j && m_Array[j])
						{
							int relationPos = i + j * m_maxCount;
							int tmpRet = m_Array[i]->NewPoint_AddExternSP(m_Array[j], m_NextTime, m_CurentRelations + relationPos, m_NextRelations + relationPos);
							if ((tmpRet & SP_STATE_ERROR_MINOR) == SP_STATE_ERROR_MINOR && in_DeltaTime > m_pCalc->Time.MinStep)
							{//выход за пределы вычисленной траектории, изменение относительной или абсолютной скрости с/на предельную
								if ((tmpRet & SP_STATE_REL_CHANGE_LS))
									doNext = -4;
								else
									if ((tmpRet & SP_STATE_HIGH_VIEW))
										doNext = -5;
								else
									doNext = 1;
							}
							//Добавить контроль на точки перегиба значения дистанции между точкой и точками видимости
						}
					if (doNext > 0 && m_Array[i]->NewPoint_CheckLevel() < 0) doNext = -2;
				}

			if (doNext < 0 && in_DeltaTime >= m_pCalc->Time.MinStep)
			{ //перезапуск с уменьшением шага
				for (int i = 0; i < m_Count; i++)
					if (m_Array[i]) m_Array[i]->NewPoint_Clear();

				if (doNext == -3)
				{
					doNext = 1;
					if (in_DeltaTime == KeyPoint - m_CurTime) KeyPoint -= m_pCalc->Time.MinStep;
					if (KeyPoint <= m_CurTime) KeyPoint = m_CurTime + m_pCalc->Time.MinStep;
					in_DeltaTime = KeyPoint - m_CurTime;
				}
				else
				{
					in_DeltaTime *= 0.6;
					doNext = 1;
				}
			}
			else
			{
				EnterCriticalSection(&m_pCalc->Group->m_cs);
				ret = SP_STATE_ОК;
				//фиксация результата и переход на следующую итерацию
				for (int i = 0; i < m_Count; i++)
					if (m_Array[i]) m_Array[i]->MoveToNewPoint(m_maxCountLimit);

				m_CurTime = m_NextTime;

				SPRelation* m_SwapRelations = m_CurentRelations;
				m_CurentRelations = m_NextRelations;
				m_NextRelations = m_SwapRelations;

				RecalcDencityAt(m_CurTime);




				//SData v_Min, v_Max;
				//SData_SD v_MinSD, v_MaxSD;

				//GetMinMaxData(&v_Min, &v_Max, &v_MinSD, &v_MaxSD);

				//SMinMaxRelation out_Min, out_Max;
				//GetMinMaxRelation(&out_Min, &out_Max);
				//if (out_Max.Speed.MMValue >= 1.0)
				//	v_MinSD.Dencity3D+=1.0;

				LeaveCriticalSection(&m_pCalc->Group->m_cs);

				doNext = -1;
			}
		}
	}
	return ret;
}


/*
int CSP_Group::NextStep(int in_maxIteration)
{
	int ret = SP_STATE_ERROR_MAIN;
	if (in_maxIteration < 1 || in_maxIteration > 4) in_maxIteration = 4;

	if (m_Array && m_Count > 1 && m_Array[0] && m_Array[1])
	{
		double deltaTime = m_CurTime - m_Array[0]->GetPrevTime(1);

		if (deltaTime < m_pCalc->Time.MinStep || deltaTime >= m_CurTime) deltaTime = m_pCalc->Time.MinStep;
		else
			if (in_maxIteration > 2) deltaTime = deltaTime / 2.0;


		int i, doNext = 1;
		int nIteration = 0;

		double timeToAdd[5];

		while (doNext > 0 && nIteration < in_maxIteration)
		{
			double m_NextTime = m_CurTime + deltaTime;
			double KeyPoint = m_NextTime;
			nIteration++;
			timeToAdd[nIteration] = m_NextTime;

			for (i = 0; i < m_Count && doNext > 0; i++)
				if (m_Array[i])
				{
					m_Array[i]->NewPoint_Begin(m_NextTime);

					//расчет новой позиции
					int tmpRet = m_Array[i]->GetDataByTime(&(m_Array[i]->m_NextData), m_NextTime, &KeyPoint);

					if ((tmpRet & SP_STATE_ABS_CHANGE_LS))
					{
						doNext = -3;
					}
					else
					{
						for (int j = 0; j < m_Count && doNext > 0; j++)
							if (i != j && m_Array[j])
							{
								tmpRet = m_Array[i]->NewPoint_AddExternSP(m_Array[j], m_NextTime, m_CurentRelations + i + j * m_maxCount, m_NextRelations + i + j * m_maxCount);
								if ((tmpRet & SP_STATE_ERROR_MINOR) == SP_STATE_ERROR_MINOR)
								{//выход за пределы вычисленной траектории, изменение относительной или абсолютной скрости с/на предельную
									if ((tmpRet & SP_STATE_REL_CHANGE_LS))
										doNext = -4;
									else 
										if ((tmpRet & SP_STATE_HIGH_VIEW))
											doNext = -5;
										//else
											//	doNext = 1;
								}
								//Добавить контроль на точки перегиба значения дистанции между точкой и точками видимости
							}
						if (doNext > 0 && m_Array[i]->NewPoint_CheckLevel() < 0) doNext = -2;
					}
				}

			if (doNext < 0 && nIteration == 1)
			{ //перезапуск с уменьшением шага
				for (i = 0; i < m_Count; i++)
					if (m_Array[i]) m_Array[i]->NewPoint_Clear();

				if (doNext == -3)
				{
					doNext = 1;
					deltaTime = KeyPoint - m_CurTime;
					//m_NextTime = KeyPoint;
				}
				else
				{
					//m_NextTime = m_CurTime;
					deltaTime *= 0.6;
					if (deltaTime < SP_PREC_TIME_STEP)	doNext = -1;
					else								doNext = 1;

				}
				nIteration--;
			}
			else
			{
				ret = SP_STATE_ОК;

				if (doNext < 0)
				{ //очистка неудачного шага !!!!!!!!! возможно зацикливание
					nIteration--;
					for (i = 0; i < m_Count; i++)
						if (m_Array[i]) m_Array[i]->NewPoint_Clear();

					if (doNext == -3)
					{
						doNext = 1;
						deltaTime = KeyPoint - m_CurTime;
						//m_NextTime = KeyPoint;
					}
				}
				else
				{ //фиксация результата и переход на следующую итерацию
					for (i = 0; i < m_Count; i++)
						if (m_Array[i]) m_Array[i]->MoveToNewPoint(m_maxCountLimit);

					m_CurTime = m_NextTime;
					RecalcDencityAt(m_CurTime);
					UpdateRelations(-2);
					if (nIteration == in_maxIteration) doNext = -4;
				}
				 

				//удаление лишних точек
				if (nIteration > 1 && doNext < 0)
					for (i = 0; i < m_Count; i++)
						if (m_Array[i]) m_Array[i]->DeletePoints(timeToAdd[1], timeToAdd[nIteration - 1]);

			}
		}
	}
	return ret;
}
*/

//для расчета интерференции
int CSP_Group::GetDencityAtPoint(SPos* out_Ptr, SPos* in_Position, double atTime, int inExcludeSPidx)
{
	int ret = -1;

	if (m_Array && out_Ptr && in_Position)
	{
		SData tmpData = { 0 };
		tmpData.position = *in_Position;
		ret = GetDencityAtPoint(out_Ptr, &tmpData, atTime, inExcludeSPidx);
	}

	return ret;
}

int CSP_Group::GetDencityAtPoint(SPos* out_Ptr, SData* in_Position, double atTime, int inExcludeSPidx)
{
	int ret = -1, i;

	if (m_Array && out_Ptr)
	{
		*out_Ptr = { 0 };
		ret++;
		for (i = 0; i < m_Count; i++)
			if (i != inExcludeSPidx && m_Array[i])
			{
				ret++;
				SPos tmp_Pos = m_Array[i]->GetCurPosition();
				if (tmp_Pos.X != in_Position->position.X || tmp_Pos.Y != in_Position->position.Y || tmp_Pos.Z != in_Position->position.Z)
				{
					SData out_Data = { 0 };
					int tmpRes = m_Array[i]->FindViewPoint(&out_Data, in_Position, atTime);
					if ((tmpRes & SP_STATE_ERROR_MINOR) != SP_STATE_ERROR_MAIN)
					{
						double dx = out_Data.position.X - in_Position->position.X;
						double dy = out_Data.position.Y - in_Position->position.Y;
						double dz = out_Data.position.Z - in_Position->position.Z;
						double Spw2 = dx * dx + dy * dy + dz * dz;
						double Spw3 = sqrt(Spw2) * Spw2;

						SPos RelSpeed = in_Position->Speed;
						RelSpeed.X -= out_Data.Speed.X;
						RelSpeed.Y -= out_Data.Speed.Y;
						RelSpeed.Z -= out_Data.Speed.Z;
						double RelSpeedPwr2 = CSpParticle::Get3D_Pwr2(RelSpeed);

						//if (Spw3 > 0.0 && RelSpeedPwr2 < m_pCalc->maxRelativeSpeed)
						//{
							out_Ptr->X += dx / Spw3;
							out_Ptr->Y += dy / Spw3;
							out_Ptr->Z += dz / Spw3;
						//}
					}
				}
			}
	}

	return ret;
}

int CSP_Group::GetDataAtPoint(SData* out_Ptr, SData* in_Position, double atTime, int inExcludeSPidx)
{
	int ret = -1, i;

	if (m_Array && out_Ptr)
	{
		*out_Ptr = { 0 };
		out_Ptr->position = in_Position->position;
		SData tmpData = { 0 };
		tmpData.position = in_Position->position;
		ret++;

		for (i = 0; i < m_Count; i++)
			if (i != inExcludeSPidx && m_Array[i])
			{
				ret++;
				SData out_Data = { 0 };
				int tmpRes = m_Array[i]->FindViewPoint(&out_Data, &tmpData, atTime);
				if ((tmpRes & SP_STATE_ERROR_MINOR) != SP_STATE_ERROR_MAIN)
				{
					double dx = out_Data.position.X - in_Position->position.X;
					double dy = out_Data.position.Y - in_Position->position.Y;
					double dz = out_Data.position.Z - in_Position->position.Z;
					double Spw2 = dx * dx + dy * dy + dz * dz;
					double Spw3 = sqrt(Spw2) * Spw2;

					SPos RelSpeed = in_Position->Speed;
					RelSpeed.X -= out_Data.Speed.X;
					RelSpeed.Y -= out_Data.Speed.Y;
					RelSpeed.Z -= out_Data.Speed.Z;
					double RelSpeedPwr2 = CSpParticle::Get3D_Pwr2(RelSpeed);

					if (Spw3 > 0.0 && RelSpeedPwr2 < m_pCalc->maxRelativeSpeed)
					{
						out_Ptr->Dencity3D.X += dx / Spw3;
						out_Ptr->Dencity3D.Y += dy / Spw3;
						out_Ptr->Dencity3D.Z += dz / Spw3;

						out_Ptr->DencityDeriv3D.X += out_Data.DencityDeriv3D.X / Spw2;
						out_Ptr->DencityDeriv3D.Y += out_Data.DencityDeriv3D.Y / Spw2;
						out_Ptr->DencityDeriv3D.Z += out_Data.DencityDeriv3D.Z / Spw2;
					}
				}
			}
	}

	return ret;
}

void CSP_Group::WriteState(FILE* in_Ptr, double in_StateTime)
{
	if (in_Ptr)
	{
		if (m_Array && m_Count > 0)
		{
			fprintf(in_Ptr, "\nGroup %s\tCount=\t%d\tTime=\t%g\n", m_name, m_Count, m_CurTime);

			for (int i = 0; i < m_Count; i++)
				if (m_Array[i])
				{
					m_Array[i]->GetStateDescription(m_tmpString, in_StateTime);
					fprintf(in_Ptr, "\t\tSParticle\t%d\t%s\n", i, m_tmpString);
				}
		}
		else
			fprintf(in_Ptr, "m_Array %p\tCSP_Group.m_Count = %d\n", m_Array, m_Count);
	}
}


void CSP_Group::WriteState(FILE* in_Ptr, int OutputType, int in_nPoints)
{
	if (in_Ptr)
	{
		if (m_Array && m_Count > 0)
		{
			switch (OutputType)
			{
			case 0:
				{
					fprintf(in_Ptr, "\nGroup %s\tCount=\t%d\tTime=\t%10.10g\n", m_name, m_Count, m_CurTime);

					for (int i = 0; i < m_Count; i++)
						if (m_Array[i])
						{
							m_Array[i]->GetStateDescription(m_tmpString, in_nPoints);
							fprintf(in_Ptr, "\tSParticle\t%d\t%s\n", i, m_tmpString);
						}
				}
				break;
			case 1:
				{
					fprintf(in_Ptr, "\nGroup %s\tCount=\t%d\tTime=\t%10.10g\n", m_name, m_Count, m_CurTime);

					for (int i = 0; i < m_Count; i++)
					{
						m_Array[i]->GetStateDescription(m_tmpString);
						fprintf(in_Ptr, "\tSParticle\t%d\t%s\n", i, m_tmpString);

						for (int j = 0; j < m_Count; j++)
							if (i != j)
							{
								SPRelation* tmpRel = m_CurentRelations + i + j * m_maxCount;
								char* out_Str = m_tmpString;
								out_Str += sprintf_s(out_Str, 1000, "\tTime=\t%10.10g\t", tmpRel->ViewPointData.TimePoint);
								out_Str += sprintf_s(out_Str, 1000, "\tVP_Point=\t%10.10g\t%10.10g\t%g", tmpRel->ViewPointData.position.X, tmpRel->ViewPointData.position.Y, tmpRel->ViewPointData.position.Z);
								out_Str += sprintf_s(out_Str, 1000, "\tVP_Speed=\t%10.10g\t%10.10g\t%10.10g", tmpRel->ViewPointData.Speed.X, tmpRel->ViewPointData.Speed.Y, tmpRel->ViewPointData.Speed.Z);
								out_Str += sprintf_s(out_Str, 1000, "\tSpeedRel=\t%10.10g\tDistRel=\t%10.10g", sqrt(tmpRel->RelativeSpeedPwr2), tmpRel->DistancePwr1);
								fprintf(in_Ptr, "\tRelation\t%d\t%s\n", j, m_tmpString);
							}
					}
				}
				break;
			}



		}
		else
			fprintf(in_Ptr, "m_Array %p\tCSP_Group.m_Count = %d\n", m_Array, m_Count);
	}
}

void CSP_Group::CalcSingleDencity(SData* DataAtPoint, SData &tmpData2)
{


	SPos RelativeSpeed = DataAtPoint->Speed;
	RelativeSpeed.X -= tmpData2.Speed.X;
	RelativeSpeed.Y -= tmpData2.Speed.Y;
	RelativeSpeed.Z -= tmpData2.Speed.Z;
	double RelativeSpeedPwr2 = CSpParticle::Get3D_Pwr2(RelativeSpeed);

	SPos Distance = { 0 };

	Distance.X = tmpData2.position.X - DataAtPoint->position.X;
	Distance.Y = tmpData2.position.Y - DataAtPoint->position.Y;
	Distance.Z = tmpData2.position.Z - DataAtPoint->position.Z;

	double DistancePwr2 = CSpParticle::Get3D_Pwr2(Distance);
	double DistancePwr1 = sqrt(DistancePwr2);
	double DistancePwr3 = DistancePwr1 * DistancePwr2;

	if (DistancePwr2 > 0.0)
	{
		SPos AddDens = { 0 };

		AddDens.X = Distance.X / DistancePwr3;
		AddDens.Y = Distance.Y / DistancePwr3;
		AddDens.Z = Distance.Z / DistancePwr3;

		if (RelativeSpeedPwr2 < m_pCalc->maxRelativeSpeed)
		{
			DataAtPoint->Dencity3D.X += AddDens.X;
			DataAtPoint->Dencity3D.Y += AddDens.Y;
			DataAtPoint->Dencity3D.Z += AddDens.Z;
		}

		DataAtPoint->Dencity += sqrt(CSpParticle::Get3D_Pwr2(AddDens));


		//////////////////////////////////////////////// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
		if (RelativeSpeedPwr2 < m_pCalc->maxRelativeSpeed)
		{
			SPos tmpPos;
			tmpPos.X = tmpData2.position.X + RelativeSpeed.X;
			tmpPos.Y = tmpData2.position.Y + RelativeSpeed.Y;
			tmpPos.Z = tmpData2.position.Z + RelativeSpeed.Z;

			double dx = tmpPos.X - DataAtPoint->position.X;
			double dy = tmpPos.Y - DataAtPoint->position.Y;
			double dz = tmpPos.Z - DataAtPoint->position.Z;

			SPos tmpDens;
			tmpDens.X = dx / DistancePwr3;
			tmpDens.Y = dy / DistancePwr3;
			tmpDens.Z = dz / DistancePwr3;

			if (m_pCalc->DencityDerivLevel > 2)
			{
				double RelSpeedPwr1 = DistancePwr2 > dx * dx + dy * dy + dz * dz ? sqrt(RelativeSpeedPwr2) : -sqrt(RelativeSpeedPwr2);
				double DensDeriv = DistancePwr1 + RelSpeedPwr1;
				if (DensDeriv == 0.0) DensDeriv += 1.0e-20;
				DensDeriv = 1.0 / DistancePwr2 - 1.0 / (DensDeriv * DensDeriv);

				DataAtPoint->DencityDeriv3D.X += fabs(RelativeSpeed.X) * DensDeriv;
				DataAtPoint->DencityDeriv3D.Y += fabs(RelativeSpeed.Y) * DensDeriv;
				DataAtPoint->DencityDeriv3D.Z += fabs(RelativeSpeed.Z) * DensDeriv;
			}
		}
	}
}

int CSP_Group::RecalcDencityAt(double atTime)
{
	int ret = 0;
	SData* DataAtPoint;
	if (m_Array && m_Count > 1 && m_Array[0] && m_Array[1])
	{
		if (m_CurTime == atTime && atTime > 0.0)
		{
			//////////!!!!!!!!!!!!!!!!!!!!!!!Если текущая или предыдущая и atTime > 0 то брать из Relations
			for (int i = 0; i < m_Count; i++)
				if (m_Array[i] && (DataAtPoint = m_Array[i]->GetCurData()))
				{
					DataAtPoint->Dencity3D = { 0 };
					DataAtPoint->DencityDeriv3D = { 0 };

					for (int j = 0; j < m_Count; j++)
						if ( i != j)
							CalcSingleDencity( DataAtPoint, m_CurentRelations[i + m_maxCount * j].ViewPointData);

					DataAtPoint->Dencity /= (double)(m_Count - 1);
				}
		}
		else
		{
			for (int i = 0; i < m_Count; i++)
				if (m_Array[i] && (DataAtPoint = m_Array[i]->GetDataAtLowPoint(atTime)))
				{
					SData tmpData2;
					DataAtPoint->Dencity3D = { 0 };
					DataAtPoint->DencityDeriv3D = { 0 };

					for (int j = 0; j < m_Count; j++)
						if (i != j && m_Array[j] && (m_Array[j]->FindViewPoint(&tmpData2, DataAtPoint, atTime) & SP_STATE_ERROR_MINOR) != SP_STATE_ERROR_MAIN)
							CalcSingleDencity(DataAtPoint, tmpData2);

					DataAtPoint->Dencity /= (double)(m_Count - 1);
				}
		}
	}
	return m_Count;
}


void CSP_Group::GetMinMaxTracePos(SPos& min_Pos, SPos& max_Pos)
{
	min_Pos.X = min_Pos.Y = min_Pos.Z = 1.0e30;
	max_Pos.X = max_Pos.Y = max_Pos.Z = -1.0e30;

	for (int i = 0; i < m_Count; i++) 
		if (m_Array[i]) 
			m_Array[i]->GetMinMaxTracePos(min_Pos, max_Pos);
}

int CSP_Group::GetIdByMaxDistance(double in_RelDist)
{
	int ret = -1;
	if (m_Array && m_Count > 2 && m_Array[0] && m_Array[1])
	{
		for (int i = 0; i < m_Count && ret < 0; i++)
		{
			ret = 1;
			for (int j = 0; j < m_Count && ret; j++)
				if (i != j && m_CurentRelations[i + m_maxCount * j].DistancePwr1 < in_RelDist) ret = 0;

			if (ret) ret = i;
		}
	}
	return ret;
}