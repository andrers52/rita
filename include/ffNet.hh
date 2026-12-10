/* **************************** EVOLUTIONARY NETWORK ************************************* */

#pragma once

#include <evoEngine.hh>
#include <vector>

/* ****************************************************************************
; Object: FFNet
; Description: evolutionary neural network. It evolves throught
;              mutation applied on a single (large!) individual.
;              NOTE: THE NETWORK INPUT IS THE SYSTEM INPUT PLUS ITS OWN OUTPUT(?).
;		           THE NETWORK IS FULLY CONNECTED (not anymore).
;**************************************************************************** */

#define INPUT_LAYER 0 /* first layer */

/* permited mutation variation for weights and biases
  (NET_LEARNING_VAR,-NET_LEARNING_VAR) */
#define NET_LEARNING_VAR 0.5f

class FFNet;

typedef FFNet *evoNetPtr;
class FFNet : public EvoEngine
{
private:
  unsigned int numNetLayers;
  unsigned int outputLayer; /* output layer index */

  std::vector<double> weights;
  /* the bias allows for some independence from inputs */
  std::vector<double> bias;
  std::vector<double> output;

  unsigned int NumNeuronsPerLayer;
  unsigned int numWeightsPerNeuron;

  unsigned int systemInputElementsNum;
  unsigned int systemOutputElementsNum;

  size_t layerOffset(unsigned int layer) const;
  size_t weightOffset(unsigned int layer,
                      unsigned int neuron,
                      unsigned int weight) const;
  double *weightRow(unsigned int layer, unsigned int neuron);
  const double *weightRow(unsigned int layer, unsigned int neuron) const;
  double &biasAt(unsigned int layer, unsigned int neuron);
  const double &biasAt(unsigned int layer, unsigned int neuron) const;
  double &outputAt(unsigned int layer, unsigned int neuron);
  const double &outputAt(unsigned int layer, unsigned int neuron) const;
  double *outputLayerData(unsigned int layer);
  const double *outputLayerData(unsigned int layer) const;

public:
  FFNet(unsigned int networkComplexity,
        unsigned int systemInputSize,
        unsigned int systemOutputSize,
        FILE *microMachinesPoolFile);
  ~FFNet();
  double *getOutput() override;
  void static exec(evoNetPtr evoNet,
                   double *inputData);
  void exec(EvoEngine* self, double *inputData) override {
    FFNet::exec((FFNet*)self, inputData);
  }
  void copy(evoNetPtr *dest);
  void mutate() override;
  void save(FILE *f) override;
  void load(FILE *f) override;
  evoNetPtr reproduce(evoNetPtr mate);
  EvoEngine* reproduce(EvoEngine* mate) override {
    return this->reproduce((FFNet*)mate);
  }
};
