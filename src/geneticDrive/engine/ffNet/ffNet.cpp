#include <algorithm>
#include <cstdlib>
#include <limits.h>
#include <math.h>
#include <memory.h>
#include <stdio.h>
#include <stdexcept>

#include <definitions.hh>
#include <ffNet.hh>

/* ***** UTILITY FUNC ******** */
double rangedRand(double low, double high)
{
  double range = high - low;
  return low + rand() / (double)RAND_MAX * range;
}

size_t FFNet::layerOffset(unsigned int layer) const
{
  return static_cast<size_t>(layer) * this->NumNeuronsPerLayer;
}

size_t FFNet::weightOffset(unsigned int layer,
                           unsigned int neuron,
                           unsigned int weight) const
{
  return ((static_cast<size_t>(layer) * this->NumNeuronsPerLayer) + neuron) *
             this->numWeightsPerNeuron +
         weight;
}

double *FFNet::weightRow(unsigned int layer, unsigned int neuron)
{
  return this->weights.data() + this->weightOffset(layer, neuron, 0);
}

const double *FFNet::weightRow(unsigned int layer, unsigned int neuron) const
{
  return this->weights.data() + this->weightOffset(layer, neuron, 0);
}

double &FFNet::biasAt(unsigned int layer, unsigned int neuron)
{
  return this->bias[this->layerOffset(layer) + neuron];
}

const double &FFNet::biasAt(unsigned int layer, unsigned int neuron) const
{
  return this->bias[this->layerOffset(layer) + neuron];
}

double &FFNet::outputAt(unsigned int layer, unsigned int neuron)
{
  return this->output[this->layerOffset(layer) + neuron];
}

const double &FFNet::outputAt(unsigned int layer, unsigned int neuron) const
{
  return this->output[this->layerOffset(layer) + neuron];
}

double *FFNet::outputLayerData(unsigned int layer)
{
  return this->output.data() + this->layerOffset(layer);
}

const double *FFNet::outputLayerData(unsigned int layer) const
{
  return this->output.data() + this->layerOffset(layer);
}

/* ****************************************************************************
; FFNet constructor
; Note: network Complexity increases network "height" and "width".
; *****************************************************************************/
FFNet::FFNet(unsigned int networkComplexity,
             unsigned int systemInputElementsNum,
             unsigned int systemOutputElementsNum,
             FILE *microMachinesPoolFile)
{
  unsigned int l, n, w;

  /* minimum is two layers (input and output) */
  /* here complexity increases network "height" */
  this->numNetLayers = 2 + networkComplexity;
  this->outputLayer = this->numNetLayers - 1; /* define last layer */

  /* let's make a "square" net.
     some weights will not be used, but it is easier to work on... */
  this->NumNeuronsPerLayer = (systemInputElementsNum > systemOutputElementsNum) ? systemInputElementsNum : systemOutputElementsNum;
  /* here complexity increases the network "width" (+1 to avoid zero...)*/
  this->NumNeuronsPerLayer *= (networkComplexity + 1);

  this->numWeightsPerNeuron = this->NumNeuronsPerLayer;

  this->systemInputElementsNum = systemInputElementsNum;
  this->systemOutputElementsNum = systemOutputElementsNum;

  size_t layerValueCount =
      static_cast<size_t>(this->numNetLayers) * this->NumNeuronsPerLayer;
  size_t weightValueCount =
      layerValueCount * this->numWeightsPerNeuron;

  this->weights.assign(weightValueCount, 0.0);
  this->bias.assign(layerValueCount, 0.0);
  this->output.assign(layerValueCount, 0.0);

  if (microMachinesPoolFile != (FILE *)NULL)
  { /* load from file */
    this->load(microMachinesPoolFile);
    return;
  }

  /* *** no file *** */
  /* check network configuration */
  if (this->NumNeuronsPerLayer < systemOutputElementsNum)
  {
    throw std::runtime_error("FFNet could not create network: insufficient size.");
  }

  /* reset initial values */

  /* set bias */
  for (l = 0; l < this->numNetLayers; l++)
    for (n = 0; n < this->NumNeuronsPerLayer; n++)
    {
      this->biasAt(l, n) = rangedRand(-0.15f, 0.15f);
      /*this->bias[l][n] = (double) 1/(rand()+1);
        if(rand()%2) this->bias[l][n] *= -1;*/
    }

  /* net weights */
  for (l = 0; l < this->numNetLayers; l++)
    for (n = 0; n < this->NumNeuronsPerLayer; n++)
      for (w = 0; w < this->numWeightsPerNeuron; w++)
      {
        this->weightRow(l, n)[w] = rangedRand(-0.15f, 0.15f);
        /*this->weights [l][n][w] = (double) 1/(rand()+1);
          if(rand()%2) this->weights [l][n][w] *= -1; */
      }
}

FFNet::~FFNet()
{
}

/* ****************************************************************************/
double *FFNet::getOutput()
{
  return this->outputLayerData(this->outputLayer);
}

/* ****************************************************************************/
void FFNet::exec(evoNetPtr evoNet,
                 double *inputData)
{
  unsigned int n; /* neuron index */
  unsigned int w; /* weight index */
  unsigned int l; /* layer index  */

  /* ********* exec input layer ********* */
  for (n = 0;
       n < evoNet->NumNeuronsPerLayer;
       n++)
  {
    double *inputWeights = evoNet->weightRow(INPUT_LAYER, n);
    evoNet->outputAt(INPUT_LAYER, n) = 0;

    for (w = 0;
         w < evoNet->systemInputElementsNum;
         w++)
    {

      /*sum weighted inputs */
      evoNet->outputAt(INPUT_LAYER, n) +=
          inputData[w] *
          inputWeights[w];

      /* changed to exponentiation to increase input differentiation
      evoNet->output[INPUT_LAYER][n] +=
        (double) pow(inputData[w],
                    evoNet->weights[INPUT_LAYER][n][w]);
      */

    } /* weights */

    /* add bias */
    evoNet->outputAt(INPUT_LAYER, n) += evoNet->biasAt(INPUT_LAYER, n);

    /* purelin func (no func) */

    /* activation func: sin
       evoNet->output[INPUT_LAYER][n] = sin(evoNet->output[INPUT_LAYER][n]);
    */

    /* McCulloch and Pitts model
       if(evoNet->output[INPUT_LAYER][n] > 0)
       evoNet->output[INPUT_LAYER][n] = (double) 1.0;
         else
       evoNet->output[INPUT_LAYER][n] = (double) 0.0;
    */

    /* sigmoid func */
    evoNet->outputAt(INPUT_LAYER, n) =
        (double)1.0 / (1.0 + exp(-evoNet->outputAt(INPUT_LAYER, n)));

  } /* input neurons */

  /* ********* exec hidden layers ********* */
  for (l = 1;                        /* after input layer... */
       l < evoNet->numNetLayers - 1; /* -1 means: do not exec output layer */
       l++)
  {

    for (n = 0; n < evoNet->NumNeuronsPerLayer; n++)
    {
      double *hiddenWeights = evoNet->weightRow(l, n);
      evoNet->outputAt(l, n) = 0;

      /* input come from other neurons */
      for (w = 0; w < evoNet->numWeightsPerNeuron; w++)
      {

        evoNet->outputAt(l, n) +=
            evoNet->outputAt(l - 1, w) *
            hiddenWeights[w];

      } /* weights */

      /* add bias */
      evoNet->outputAt(l, n) += evoNet->biasAt(l, n);

      /* activation func: sin
      evoNet->output[l][n] = sin(evoNet->output[l][n]);
      */

      /* McCulloch and Pitts model
         if(evoNet->output[l][n] > 0)
         evoNet->output[l][n] = (double) 1.0;
         else
         evoNet->output[l][n] = (double) 0.0;
      */

      /* sigmoid func */
      evoNet->outputAt(l, n) =
          (double)1.0 / (1.0 + exp(-evoNet->outputAt(l, n)));

    } /* neurons */
  }   /* layers */

  /* ********* exec output layer ********* */
  for (n = 0; n < evoNet->NumNeuronsPerLayer; n++)
  {
    double *outputWeights = evoNet->weightRow(evoNet->outputLayer, n);
    evoNet->outputAt(evoNet->outputLayer, n) = 0;

    for (w = 0; w < evoNet->numWeightsPerNeuron; w++)
    {

      /*sum weighted inputs
      evoNet->output[evoNet->outputLayer][n] +=
        evoNet->output[evoNet->outputLayer-1][w] *
        evoNet->weights[evoNet->outputLayer][n][w];
      */

      /* changed to exponentiation to increase coverage */
      evoNet->outputAt(evoNet->outputLayer, n) +=
          (double)pow(evoNet->outputAt(evoNet->outputLayer - 1, w),
                      outputWeights[w]);
    } /* weights */

    /* add bias */
    evoNet->outputAt(evoNet->outputLayer, n) +=
        evoNet->biasAt(evoNet->outputLayer, n);

    /* goes out straight from exponentiation (and bias)... */

  } /* neurons */
}

/* ****************************************************************************
; copy one net into another
; *****************************************************************************/
void FFNet::copy(evoNetPtr *dest)
{
  if (*dest == (evoNetPtr)NULL ||
      (*dest)->numNetLayers != this->numNetLayers ||
      (*dest)->NumNeuronsPerLayer != this->NumNeuronsPerLayer ||
      (*dest)->numWeightsPerNeuron != this->numWeightsPerNeuron ||
      (*dest)->systemInputElementsNum != this->systemInputElementsNum ||
      (*dest)->systemOutputElementsNum != this->systemOutputElementsNum)
  {
    delete *dest;
    *dest = new FFNet(this->numNetLayers - 2,
                      this->systemInputElementsNum,
                      this->systemOutputElementsNum,
                      (FILE *)NULL);
  }

  (*dest)->weights = this->weights;
  (*dest)->bias = this->bias;
  std::fill((*dest)->output.begin(), (*dest)->output.end(), 0.0);
}

/* ****************************************************************************
; FFNet mutation operator
; *****************************************************************************/
void FFNet::mutate()
{
  /* change value */
  double *value;

  int layer, neuron;

  layer = rand() % this->numNetLayers;
  neuron = rand() % this->NumNeuronsPerLayer;

  /* what to change? */
  if (rand() % 2)
  {
    /* change bias */
    value = &this->biasAt((unsigned int)layer, (unsigned int)neuron);
  }
  else
  {
    /* change weights */
    int weight = rand() % this->numWeightsPerNeuron;
    value = &this->weightRow((unsigned int)layer, (unsigned int)neuron)[weight];
  }

  /* (slightly) change the value */
  *value += rangedRand(-NET_LEARNING_VAR, NET_LEARNING_VAR);
}

/* ****************************************************************************/
void FFNet::save(FILE *f)
{
  if (!this->weights.empty())
    fwrite(this->weights.data(),
           sizeof(double),
           this->weights.size(),
           f);

  if (!this->bias.empty())
    fwrite(this->bias.data(),
           sizeof(double),
           this->bias.size(),
           f);
}

/* ****************************************************************************/
void FFNet::load(FILE *f)
{
  if (!this->weights.empty())
    fread(this->weights.data(),
          sizeof(double),
          this->weights.size(),
          f);

  if (!this->bias.empty())
    fread(this->bias.data(),
          sizeof(double),
          this->bias.size(),
          f);
}

//------------------------------------------------------

/* ****************************************************************************/
evoNetPtr FFNet::reproduce(evoNetPtr mate)
{

  unsigned int i, j, k;

  evoNetPtr newEvoNet = (evoNetPtr)NULL;

  /* set initial values from this one */
  this->copy(&newEvoNet);

  /* mix weights and biases */

  for (i = 0; i < this->numNetLayers; i++)
  {
    for (j = 0; j < this->NumNeuronsPerLayer; j++)
    {
      /* get parents parts */
      if (rand() % 2)
      {
        newEvoNet->biasAt(i, j) = mate->biasAt(i, j);
      }

      /* mix parents
      newEvoNet->bias[i][j] =
        (this->bias[i][j] + mate->bias[i][j]) / 2.0;
      */

      for (k = 0; k < this->numWeightsPerNeuron; k++)
      {
        /* get parents parts */
        if (rand() % 2)
        {
          newEvoNet->weightRow(i, j)[k] = mate->weightRow(i, j)[k];
        }

        /* mix parents
        newEvoNet->weights[i][j][k] =
          (this->weights[i][j][k] + mate->weights[i][j][k]) / 2.0;
        */
      }
    }
  }

  return newEvoNet;
}
